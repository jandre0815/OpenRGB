/*---------------------------------------------------------*\
| RoyalKludgeControllerDetect.cpp                           |
|                                                           |
|   Detector for Royal Kludge (RK) keyboards               |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "DetectionManager.h"
#include "RGBController_RoyalKludgeKeyboard.h"

/*---------------------------------------------------------*\
| RK keyboards use Sinowealth's vendor ID. Only product IDs |
| verified on real hardware are listed here, because other  |
| vendors reuse Sinowealth VID/PID pairs.                   |
\*---------------------------------------------------------*/
#define RK_VID                          0x258A
#define RK_R98_PRO_GER_PID              0x0215      /* RK R98 Pro, German ISO, wired */

DetectedControllers DetectRoyalKludgeKeyboardControllers(hid_device_info* info, const std::string& name)
{
    DetectedControllers detected_controllers;
    hid_device*         dev;

    dev = hid_open_path(info->path);

    if(dev)
    {
        RoyalKludgeKeyboardController* controller = new RoyalKludgeKeyboardController(dev, info->path, name);

        /*-------------------------------------------------*\
        | Two collections match interface/page/usage; keep  |
        | only the one that answers the handshake           |
        \*-------------------------------------------------*/
        if(!controller->IsValid())
        {
            delete controller;
            return(detected_controllers);
        }

        RGBController_RoyalKludgeKeyboard* rgb_controller = new RGBController_RoyalKludgeKeyboard(controller);

        detected_controllers.push_back(rgb_controller);
    }

    return(detected_controllers);
}

/*---------------------------------------------------------*\
| Interface 1, usage page 0xFF02, usage 1: the collection   |
| carrying feature report 9 (520 bytes)                     |
\*---------------------------------------------------------*/
REGISTER_HID_DETECTOR_IPU("Royal Kludge RK R98 Pro", DetectRoyalKludgeKeyboardControllers, RK_VID, RK_R98_PRO_GER_PID, 1, 0xFF02, 1);
