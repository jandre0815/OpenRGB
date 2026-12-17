/*---------------------------------------------------------*\
| RGBController_RoyalKludgeKeyboard.h                       |
|                                                           |
|   RGBController for Royal Kludge (RK) keyboards           |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <atomic>
#include <chrono>
#include <thread>
#include "RGBController.h"
#include "RoyalKludgeKeyboardController.h"

class RGBController_RoyalKludgeKeyboard : public RGBController
{
public:
    RGBController_RoyalKludgeKeyboard(RoyalKludgeKeyboardController* controller_ptr);
    ~RGBController_RoyalKludgeKeyboard();

    void SetupZones();

    void DeviceUpdateLEDs();
    void DeviceUpdateZoneLEDs(int zone);
    void DeviceUpdateSingleLED(int led);

    void DeviceUpdateMode();
    void DeviceSaveMode();

private:
    RoyalKludgeKeyboardController*                      controller;

    /*-----------------------------------------------------*\
    | The keyboard drops back to its saved effect shortly   |
    | after live frames stop, so the last frame is          |
    | resent periodically while nothing else is sent. The   |
    | same thread sends frames held back by the 30 fps cap. |
    \*-----------------------------------------------------*/
    std::atomic<bool>                                   keepalive_thread_run;
    std::atomic<bool>                                   frame_set;      /* true once OpenRGB set colours        */
    std::atomic<bool>                                   frame_pending;  /* update held back by the frame limit  */
    std::thread                                         keepalive_thread;
    std::chrono::time_point<std::chrono::steady_clock>  last_update_time;

    void KeepaliveThreadFunction();
    std::vector<RGBColor> BuildFrame();
    void SendFrame();
};
