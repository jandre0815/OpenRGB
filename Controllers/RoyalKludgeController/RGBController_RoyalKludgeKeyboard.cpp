/*---------------------------------------------------------*\
| RGBController_RoyalKludgeKeyboard.cpp                     |
|                                                           |
|   RGBController for Royal Kludge (RK) keyboards           |
|                                                           |
|   This file is part of the OpenRGB project                |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "RGBControllerKeyNames.h"
#include "RGBController_RoyalKludgeKeyboard.h"

using namespace std::chrono_literals;

#define RK_MIN_FRAME_INTERVAL   33ms    /* firmware shows at most ~30 live frames/s; faster frames get garbled */
#define RK_KEEPALIVE_PERIOD     250ms   /* keyboard holds a live frame for over 1 s (measured), so 4 frames/s is plenty */

/*---------------------------------------------------------*\
| RK R98 Pro, ISO (German) layout                           |
|   The firmware LED index is column * 6 + row, so the      |
|   matrix position follows directly from it. Verified key  |
|   by key on the device; the volume knob LED (108) sits    |
|   right of Page Down. Keys are named by their US-layout   |
|   position, as elsewhere in OpenRGB (German Z = KEY_EN_Y). |
\*---------------------------------------------------------*/
typedef struct
{
    unsigned int    index;      /* firmware LED index   */
    const char*     name;
} rk_led;

static const rk_led r98pro_leds[] =
{
    /* row 0 */
    {   0, KEY_EN_ESCAPE         }, {   6, KEY_EN_F1             }, {  12, KEY_EN_F2             },
    {  18, KEY_EN_F3             }, {  24, KEY_EN_F4             }, {  30, KEY_EN_F5             },
    {  36, KEY_EN_F6             }, {  42, KEY_EN_F7             }, {  48, KEY_EN_F8             },
    {  54, KEY_EN_F9             }, {  60, KEY_EN_F10            }, {  66, KEY_EN_F11            },
    {  72, KEY_EN_F12            }, {  78, KEY_EN_DELETE         }, {  90, KEY_EN_PRINT_SCREEN   },
    {  96, KEY_EN_PAGE_UP        }, { 102, KEY_EN_PAGE_DOWN      }, { 108, "Volume Knob"         },
    /* row 1 */
    {   1, KEY_EN_BACK_TICK      }, {   7, KEY_EN_1              }, {  13, KEY_EN_2              },
    {  19, KEY_EN_3              }, {  25, KEY_EN_4              }, {  31, KEY_EN_5              },
    {  37, KEY_EN_6              }, {  43, KEY_EN_7              }, {  49, KEY_EN_8              },
    {  55, KEY_EN_9              }, {  61, KEY_EN_0              }, {  67, KEY_EN_MINUS          },
    {  73, KEY_EN_EQUALS         }, {  79, KEY_EN_BACKSPACE      }, {  91, KEY_EN_NUMPAD_LOCK    },
    {  97, KEY_EN_NUMPAD_DIVIDE  }, { 103, KEY_EN_NUMPAD_TIMES   }, { 109, KEY_EN_NUMPAD_MINUS   },
    /* row 2 */
    {   2, KEY_EN_TAB            }, {   8, KEY_EN_Q              }, {  14, KEY_EN_W              },
    {  20, KEY_EN_E              }, {  26, KEY_EN_R              }, {  32, KEY_EN_T              },
    {  38, KEY_EN_Y              }, {  44, KEY_EN_U              }, {  50, KEY_EN_I              },
    {  56, KEY_EN_O              }, {  62, KEY_EN_P              }, {  68, KEY_EN_LEFT_BRACKET   },
    {  74, KEY_EN_RIGHT_BRACKET  }, {  81, KEY_EN_ISO_ENTER      }, {  92, KEY_EN_NUMPAD_7       },
    {  98, KEY_EN_NUMPAD_8       }, { 104, KEY_EN_NUMPAD_9       }, { 110, KEY_EN_NUMPAD_PLUS    },
    /* row 3 */
    {   3, KEY_EN_CAPS_LOCK      }, {   9, KEY_EN_A              }, {  15, KEY_EN_S              },
    {  21, KEY_EN_D              }, {  27, KEY_EN_F              }, {  33, KEY_EN_G              },
    {  39, KEY_EN_H              }, {  45, KEY_EN_J              }, {  51, KEY_EN_K              },
    {  57, KEY_EN_L              }, {  63, KEY_EN_SEMICOLON      }, {  69, KEY_EN_QUOTE          },
    {  75, KEY_EN_POUND          }, {  93, KEY_EN_NUMPAD_4       }, {  99, KEY_EN_NUMPAD_5       },
    { 105, KEY_EN_NUMPAD_6       },
    /* row 4 */
    {   4, KEY_EN_LEFT_SHIFT     }, {  10, KEY_EN_ISO_BACK_SLASH }, {  16, KEY_EN_Z              },
    {  22, KEY_EN_X              }, {  28, KEY_EN_C              }, {  34, KEY_EN_V              },
    {  40, KEY_EN_B              }, {  46, KEY_EN_N              }, {  52, KEY_EN_M              },
    {  58, KEY_EN_COMMA          }, {  64, KEY_EN_PERIOD         }, {  70, KEY_EN_FORWARD_SLASH  },
    {  82, KEY_EN_RIGHT_SHIFT    }, {  88, KEY_EN_UP_ARROW       }, {  94, KEY_EN_NUMPAD_1       },
    { 100, KEY_EN_NUMPAD_2       }, { 106, KEY_EN_NUMPAD_3       }, { 112, KEY_EN_NUMPAD_ENTER   },
    /* row 5 */
    {   5, KEY_EN_LEFT_CONTROL   }, {  11, KEY_EN_LEFT_WINDOWS   }, {  17, KEY_EN_LEFT_ALT       },
    {  35, KEY_EN_SPACE          }, {  53, KEY_EN_RIGHT_ALT      }, {  59, KEY_EN_RIGHT_FUNCTION },
    {  83, KEY_EN_LEFT_ARROW     }, {  89, KEY_EN_DOWN_ARROW     }, {  95, KEY_EN_RIGHT_ARROW    },
    { 101, KEY_EN_NUMPAD_0       }, { 107, KEY_EN_NUMPAD_PERIOD  },
};

#define R98PRO_LED_COUNT        (sizeof(r98pro_leds) / sizeof(r98pro_leds[0]))
#define R98PRO_MATRIX_ROWS      6
#define R98PRO_MATRIX_COLS      21

/**------------------------------------------------------------------*\
    @name Royal Kludge Keyboard
    @category Keyboard
    @type USB
    @save :white_check_mark:
    @direct :white_check_mark:
    @effects :x:
    @detectors DetectRoyalKludgeKeyboardControllers
    @comment Direct mode uses the keyboard's live frame command, which
        is not saved to flash. The keyboard returns to its own saved
        effect shortly after OpenRGB stops sending frames, and
        when all LEDs are set to black.
\*-------------------------------------------------------------------*/

RGBController_RoyalKludgeKeyboard::RGBController_RoyalKludgeKeyboard(RoyalKludgeKeyboardController* controller_ptr)
{
    controller                  = controller_ptr;

    name                        = controller->GetName();
    vendor                      = "Royal Kludge";
    type                        = DEVICE_TYPE_KEYBOARD;
    description                 = "Royal Kludge Keyboard Device";
    version                     = controller->GetFirmwareVersion();
    serial                      = controller->GetSerial();
    location                    = controller->GetLocation();

    /*-----------------------------------------------------*\
    | A frame takes ~6 ms over USB. Clear the update flag   |
    | before sending, so a frame requested during a send is |
    | sent next instead of dropped (effects stutter else).  |
    \*-----------------------------------------------------*/
    flags                      |= CONTROLLER_FLAG_RESET_BEFORE_UPDATE;

    mode Direct;
    Direct.name                 = "Direct";
    Direct.value                = 0;
    Direct.flags                = MODE_FLAG_HAS_PER_LED_COLOR | MODE_FLAG_HAS_BRIGHTNESS | MODE_FLAG_MANUAL_SAVE;
    Direct.color_mode           = MODE_COLORS_PER_LED;
    Direct.brightness_min       = 0;
    Direct.brightness_max       = 100;
    Direct.brightness           = 100;
    modes.push_back(Direct);

    SetupZones();

    last_update_time            = std::chrono::steady_clock::now();
    frame_set                   = false;
    frame_pending               = false;
    keepalive_thread_run        = true;
    keepalive_thread            = std::thread(&RGBController_RoyalKludgeKeyboard::KeepaliveThreadFunction, this);
}

RGBController_RoyalKludgeKeyboard::~RGBController_RoyalKludgeKeyboard()
{
    keepalive_thread_run = false;
    keepalive_thread.join();

    Shutdown();

    delete controller;
}

void RGBController_RoyalKludgeKeyboard::SetupZones()
{
    static unsigned int matrix_map[R98PRO_MATRIX_ROWS][R98PRO_MATRIX_COLS];

    for(unsigned int row = 0; row < R98PRO_MATRIX_ROWS; row++)
    {
        for(unsigned int col = 0; col < R98PRO_MATRIX_COLS; col++)
        {
            matrix_map[row][col] = NA;
        }
    }

    for(unsigned int led_idx = 0; led_idx < R98PRO_LED_COUNT; led_idx++)
    {
        unsigned int fw_index = r98pro_leds[led_idx].index;
        matrix_map[fw_index % R98PRO_MATRIX_ROWS][fw_index / R98PRO_MATRIX_ROWS] = led_idx;
    }

    zone KB_zone;
    KB_zone.name                = ZONE_EN_KEYBOARD;
    KB_zone.type                = ZONE_TYPE_MATRIX;
    KB_zone.leds_min            = R98PRO_LED_COUNT;
    KB_zone.leds_max            = R98PRO_LED_COUNT;
    KB_zone.leds_count          = R98PRO_LED_COUNT;
    KB_zone.matrix_map.Set(R98PRO_MATRIX_ROWS, R98PRO_MATRIX_COLS, (unsigned int*)&matrix_map);
    zones.push_back(KB_zone);

    leds.clear();
    colors.clear();

    for(unsigned int led_idx = 0; led_idx < R98PRO_LED_COUNT; led_idx++)
    {
        led new_led;
        new_led.name            = r98pro_leds[led_idx].name;
        new_led.value           = r98pro_leds[led_idx].index;
        leds.push_back(new_led);
    }

    SetupColors();
}

/*---------------------------------------------------------*\
| Map OpenRGB colours to firmware slots, scaled by the      |
| Direct mode brightness (done here in software, so the     |
| keyboard's own brightness setting in flash is untouched). |
\*---------------------------------------------------------*/
std::vector<RGBColor> RGBController_RoyalKludgeKeyboard::BuildFrame()
{
    std::vector<RGBColor> frame(RK_LED_SLOTS, ToRGBColor(0, 0, 0));
    unsigned int          brightness = modes[0].brightness;

    for(std::size_t led_idx = 0; led_idx < leds.size() && led_idx < colors.size(); led_idx++)
    {
        RGBColor color = colors[led_idx];
        frame[leds[led_idx].value] = ToRGBColor(RGBGetRValue(color) * brightness / 100,
                                                RGBGetGValue(color) * brightness / 100,
                                                RGBGetBValue(color) * brightness / 100);
    }

    return(frame);
}

void RGBController_RoyalKludgeKeyboard::SendFrame()
{
    std::vector<RGBColor> frame = BuildFrame();

    /*-----------------------------------------------------*\
    | The keyboard does not hold an all-black live frame    |
    | (it flickers against its saved effect), so all-black  |
    | means: stop sending and let the keyboard show its own |
    | saved effect. This also covers OpenRGB's black start  |
    | colours before any profile or colour is applied.      |
    \*-----------------------------------------------------*/
    bool all_black = true;
    for(const RGBColor& color : frame)
    {
        if(color != ToRGBColor(0, 0, 0))
        {
            all_black = false;
            break;
        }
    }

    if(all_black)
    {
        frame_set     = false;
        frame_pending = false;
        return;
    }

    /*-----------------------------------------------------*\
    | The keyboard only displays ~30 live frames per second;|
    | sent faster, it shows them erratically. A frame due   |
    | too early is left pending and the keep-alive thread   |
    | sends the newest colours once the interval has passed.|
    \*-----------------------------------------------------*/
    if((std::chrono::steady_clock::now() - last_update_time) < RK_MIN_FRAME_INTERVAL)
    {
        frame_pending = true;
        return;
    }

    controller->SendLiveFrame(frame);
    last_update_time = std::chrono::steady_clock::now();
    frame_pending    = false;
    frame_set        = true;
}

void RGBController_RoyalKludgeKeyboard::DeviceUpdateLEDs()
{
    SendFrame();
}

void RGBController_RoyalKludgeKeyboard::DeviceUpdateZoneLEDs(int /*zone*/)
{
    SendFrame();
}

void RGBController_RoyalKludgeKeyboard::DeviceUpdateSingleLED(int /*led*/)
{
    SendFrame();
}

void RGBController_RoyalKludgeKeyboard::DeviceUpdateMode()
{
    /*-----------------------------------------------------*\
    | Only Direct mode exists; this is called when its      |
    | brightness changes. Resend with the new brightness.   |
    \*-----------------------------------------------------*/
    SendFrame();
}

void RGBController_RoyalKludgeKeyboard::DeviceSaveMode()
{
    /*-----------------------------------------------------*\
    | "Save to device": store the current colours (with     |
    | brightness applied) as the keyboard's own static      |
    | lighting, shown whenever OpenRGB is not streaming.    |
    | This is the only place that writes flash.             |
    \*-----------------------------------------------------*/
    controller->SaveStaticColors(BuildFrame());
}

void RGBController_RoyalKludgeKeyboard::KeepaliveThreadFunction()
{
    /*-----------------------------------------------------*\
    | Only keep frames alive once OpenRGB has set colours.  |
    | Before that the colours are all black, and the        |
    | keyboard treats an all-black live frame like "no live |
    | data", flickering between black and its saved effect. |
    | Until then it simply keeps showing its saved effect.  |
    \*-----------------------------------------------------*/
    while(keepalive_thread_run.load())
    {
        std::chrono::steady_clock::duration since_last = std::chrono::steady_clock::now() - last_update_time;

        if((frame_pending.load() && since_last >= RK_MIN_FRAME_INTERVAL)
        || (frame_set.load()     && since_last >= RK_KEEPALIVE_PERIOD))
        {
            UpdateLEDs();
        }

        std::this_thread::sleep_for(2ms);
    }
}
