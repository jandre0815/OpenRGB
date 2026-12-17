/*---------------------------------------------------------*\
| RoyalKludgeKeyboardController.h                           |
|                                                           |
|   Driver for Royal Kludge (RK) keyboards using the        |
|   "BeiYing" feature report protocol (RK R98 Pro)          |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <mutex>
#include <string>
#include <vector>
#include <hidapi.h>
#include "RGBController.h"

/*---------------------------------------------------------*\
| Protocol constants                                        |
|   All commands are feature report 9, 519 data bytes:      |
|   [0] cmd [1] sub [2] profile [3] package count (1)       |
|   [4] package index (0) [5..6] payload length LE [7..]    |
\*---------------------------------------------------------*/
#ifndef NA
#define NA                          0xFFFFFFFF  /* empty matrix position */
#endif

#define RK_REPORT_ID                9
#define RK_REPORT_SIZE              520     /* report ID + 519 data bytes   */
#define RK_LED_SLOTS                126     /* firmware LED index 0..125    */
#define RK_SETTINGS_SIZE            128
#define RK_SETTINGS_MODE_OFFSET     33      /* lighting mode byte in the settings block */
#define RK_LIGHT_MODE_CUSTOM        0x13    /* per-key custom (static) lighting mode    */
#define RK_PROFILE                  0       /* onboard profile used for saved colours   */

enum
{
    RK_CMD_SET_SETTINGS     = 0x04,     /* write 128-byte settings block (flash)           */
    RK_CMD_SAVE_COLORS      = 0x06,     /* saved per-key colours (flash), planar R.. G.. B */
    RK_CMD_LIVE_COLORS      = 0x08,     /* live frame, NOT saved to flash, G,R,B per LED   */
    RK_CMD_GET_SETTINGS     = 0x84,     /* read 128-byte settings block                    */
    RK_CMD_GET_INFO         = 0x82,     /* handshake / firmware version                    */
};

class RoyalKludgeKeyboardController
{
public:
    RoyalKludgeKeyboardController(hid_device* dev_handle, const char* path, std::string dev_name);
    ~RoyalKludgeKeyboardController();

    std::string GetLocation();
    std::string GetName();
    std::string GetSerial();
    std::string GetFirmwareVersion();

    /*-----------------------------------------------------*\
    | True if this HID collection answered the handshake.   |
    | The keyboard exposes two collections with the same    |
    | interface/usage page/usage; only one carries report 9.|
    \*-----------------------------------------------------*/
    bool        IsValid();

    /*-----------------------------------------------------*\
    | colors[i] is the colour for firmware LED index i      |
    | (RK_LED_SLOTS entries). Uses the live command only:   |
    | nothing is written to the keyboard's flash.           |
    \*-----------------------------------------------------*/
    void        SendLiveFrame(const std::vector<RGBColor>& colors);

    /*-----------------------------------------------------*\
    | Save colours as the keyboard's own static lighting:   |
    | per-key colours (0x06) + switch to custom mode. This  |
    | WRITES FLASH (2 writes): call only on explicit user   |
    | request ("Save to device"), never per frame.          |
    \*-----------------------------------------------------*/
    bool        SaveStaticColors(const std::vector<RGBColor>& colors);

private:
    hid_device* dev;
    std::mutex  dev_mutex;
    std::string location;
    std::string name;
    std::string firmware_version;

    void        Handshake();
};
