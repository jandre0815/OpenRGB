/*---------------------------------------------------------*\
| RoyalKludgeKeyboardController.cpp                         |
|                                                           |
|   Driver for Royal Kludge (RK) keyboards using the        |
|   "BeiYing" feature report protocol (RK R98 Pro)          |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include <chrono>
#include <cstring>
#include <thread>
#include "RoyalKludgeKeyboardController.h"
#include "StringUtils.h"

RoyalKludgeKeyboardController::RoyalKludgeKeyboardController(hid_device* dev_handle, const char* path, std::string dev_name)
{
    dev         = dev_handle;
    location    = path;
    name        = dev_name;

    Handshake();
}

RoyalKludgeKeyboardController::~RoyalKludgeKeyboardController()
{
    hid_close(dev);
}

std::string RoyalKludgeKeyboardController::GetLocation()
{
    return("HID: " + location);
}

std::string RoyalKludgeKeyboardController::GetName()
{
    return(name);
}

std::string RoyalKludgeKeyboardController::GetSerial()
{
    wchar_t serial_string[128];
    int ret = hid_get_serial_number_string(dev, serial_string, 128);

    if(ret != 0)
    {
        return("");
    }

    return(StringUtils::wchar_to_string(serial_string));
}

std::string RoyalKludgeKeyboardController::GetFirmwareVersion()
{
    return(firmware_version);
}

bool RoyalKludgeKeyboardController::IsValid()
{
    return(!firmware_version.empty());
}

/*---------------------------------------------------------*\
| The official tools send this request on connect and read  |
| the reply ~500 ms later. Reply bytes 16/17 hold the       |
| firmware version (e.g. 30 02 = S30.02).                   |
\*---------------------------------------------------------*/
void RoyalKludgeKeyboardController::Handshake()
{
    unsigned char buf[RK_REPORT_SIZE];

    memset(buf, 0, sizeof(buf));
    buf[0] = RK_REPORT_ID;
    buf[1] = RK_CMD_GET_INFO;
    buf[2] = 0x01;
    buf[4] = 0x01;
    buf[6] = 0x0A;

    std::lock_guard<std::mutex> lock(dev_mutex);

    if(hid_send_feature_report(dev, buf, sizeof(buf)) < 0)
    {
        return;
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    memset(buf, 0, sizeof(buf));
    buf[0] = RK_REPORT_ID;

    if(hid_get_feature_report(dev, buf, sizeof(buf)) >= 18 && buf[1] == RK_CMD_GET_INFO)
    {
        char version[16];
        snprintf(version, sizeof(version), "%X.%02X", buf[16], buf[17]);
        firmware_version = version;
    }
}

void RoyalKludgeKeyboardController::SendLiveFrame(const std::vector<RGBColor>& colors)
{
    unsigned char buf[RK_REPORT_SIZE];
    const unsigned int payload_len = RK_LED_SLOTS * 3;

    memset(buf, 0, sizeof(buf));
    buf[0] = RK_REPORT_ID;
    buf[1] = RK_CMD_LIVE_COLORS;
    buf[4] = 0x01;                          /* package count        */
    buf[6] = payload_len & 0xFF;            /* payload length, LE   */
    buf[7] = payload_len >> 8;

    /*-----------------------------------------------------*\
    | Live frames are interleaved G, R, B per LED           |
    | (the saved per-key command 0x06 is planar R..G..B)    |
    \*-----------------------------------------------------*/
    for(unsigned int i = 0; i < RK_LED_SLOTS && i < colors.size(); i++)
    {
        buf[8 + i * 3 + 0] = RGBGetGValue(colors[i]);
        buf[8 + i * 3 + 1] = RGBGetRValue(colors[i]);
        buf[8 + i * 3 + 2] = RGBGetBValue(colors[i]);
    }

    std::lock_guard<std::mutex> lock(dev_mutex);
    hid_send_feature_report(dev, buf, sizeof(buf));
}

bool RoyalKludgeKeyboardController::SaveStaticColors(const std::vector<RGBColor>& colors)
{
    unsigned char buf[RK_REPORT_SIZE];
    const unsigned int color_len = RK_LED_SLOTS * 3;

    std::lock_guard<std::mutex> lock(dev_mutex);

    /*-----------------------------------------------------*\
    | 1. Per-key colours, planar: R[126], G[126], B[126]    |
    \*-----------------------------------------------------*/
    memset(buf, 0, sizeof(buf));
    buf[0] = RK_REPORT_ID;
    buf[1] = RK_CMD_SAVE_COLORS;
    buf[3] = RK_PROFILE;
    buf[4] = 0x01;
    buf[6] = color_len & 0xFF;
    buf[7] = color_len >> 8;

    for(unsigned int i = 0; i < RK_LED_SLOTS && i < colors.size(); i++)
    {
        buf[8 + i]                      = RGBGetRValue(colors[i]);
        buf[8 + RK_LED_SLOTS + i]       = RGBGetGValue(colors[i]);
        buf[8 + RK_LED_SLOTS * 2 + i]   = RGBGetBValue(colors[i]);
    }

    if(hid_send_feature_report(dev, buf, sizeof(buf)) < 0)
    {
        return(false);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    /*-----------------------------------------------------*\
    | 2. Read the settings block, change only the mode byte |
    |    and write it back, as the official configurator    |
    |    does. Skipped if already in custom mode.           |
    \*-----------------------------------------------------*/
    memset(buf, 0, sizeof(buf));
    buf[0] = RK_REPORT_ID;
    buf[1] = RK_CMD_GET_SETTINGS;
    buf[3] = RK_PROFILE;
    buf[4] = 0x01;
    buf[6] = RK_SETTINGS_SIZE;

    if(hid_send_feature_report(dev, buf, sizeof(buf)) < 0)
    {
        return(false);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    memset(buf, 0, sizeof(buf));
    buf[0] = RK_REPORT_ID;
    if(hid_get_feature_report(dev, buf, sizeof(buf)) < 8 + RK_SETTINGS_SIZE || buf[1] != RK_CMD_GET_SETTINGS)
    {
        return(false);
    }

    unsigned char settings[RK_SETTINGS_SIZE];
    memcpy(settings, &buf[8], RK_SETTINGS_SIZE);

    if(settings[RK_SETTINGS_MODE_OFFSET] == RK_LIGHT_MODE_CUSTOM)
    {
        return(true);
    }
    settings[RK_SETTINGS_MODE_OFFSET] = RK_LIGHT_MODE_CUSTOM;

    memset(buf, 0, sizeof(buf));
    buf[0] = RK_REPORT_ID;
    buf[1] = RK_CMD_SET_SETTINGS;
    buf[3] = RK_PROFILE;
    buf[4] = 0x01;
    buf[6] = RK_SETTINGS_SIZE;
    memcpy(&buf[8], settings, RK_SETTINGS_SIZE);

    if(hid_send_feature_report(dev, buf, sizeof(buf)) < 0)
    {
        return(false);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    return(true);
}
