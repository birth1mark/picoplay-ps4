#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <fstream>
#include <iostream>
#include <vector>
#include <string>
#include <set>
#include <algorithm>
#include <stdlib.h>

using namespace std;

#include "../../SDL2Common/source/sdl2basehost.h"
#include "../../../source/host.h"
#include "../../../source/hostVmShared.h"
#include "../../../source/nibblehelpers.h"
#include "../../../source/logger.h"
#include "../../../source/filehelpers.h"

// SDL2 includes
#include <SDL2/SDL.h>
#include <SDL2/SDL_events.h>
#include <SDL2/SDL_gamecontroller.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>

#define WINDOW_SIZE_X 1920
#define WINDOW_SIZE_Y 1080

// OpenOrbis SDL2 requires the software renderer (PS4_CreateRenderer is a stub)
#define WINDOW_FLAGS 0
#define RENDERER_FLAGS SDL_RENDERER_SOFTWARE
#define PIXEL_FORMAT SDL_PIXELFORMAT_ARGB8888

// OpenOrbis SDL_sysjoystick.c DualShock 4 button indices (SDL_JOYBUTTONDOWN / SDL_JOYBUTTONUP)
enum OrbisSdlJoyButton {
    PS4_JOY_BTN_CROSS     = 0,
    PS4_JOY_BTN_CIRCLE    = 1,
    PS4_JOY_BTN_SQUARE    = 2,
    PS4_JOY_BTN_TRIANGLE  = 3,
    PS4_JOY_BTN_L1        = 4,
    PS4_JOY_BTN_R1        = 5,
    PS4_JOY_BTN_OPTIONS   = 9,
    PS4_JOY_BTN_L3        = 11,
    PS4_JOY_BTN_R3        = 12,
    PS4_JOY_BTN_DPAD_UP   = 13,
    PS4_JOY_BTN_DPAD_DOWN = 14,
    PS4_JOY_BTN_DPAD_LEFT = 15,
    PS4_JOY_BTN_DPAD_RIGHT= 16,
    PS4_JOY_BTN_TOUCHPAD  = 17,
    PS4_JOY_BTN_L2        = 18,
    PS4_JOY_BTN_R2        = 19
};

// DualShock 4 button mappings for SDL_CONTROLLER_BUTTON
#define DS4_BTN_CROSS       SDL_CONTROLLER_BUTTON_A
#define DS4_BTN_CIRCLE      SDL_CONTROLLER_BUTTON_B
#define DS4_BTN_SQUARE      SDL_CONTROLLER_BUTTON_X
#define DS4_BTN_TRIANGLE    SDL_CONTROLLER_BUTTON_Y
#define DS4_BTN_OPTIONS     SDL_CONTROLLER_BUTTON_START
#define DS4_BTN_SHARE       SDL_CONTROLLER_BUTTON_BACK
#define DS4_BTN_L1          SDL_CONTROLLER_BUTTON_LEFTSHOULDER
#define DS4_BTN_R1          SDL_CONTROLLER_BUTTON_RIGHTSHOULDER
#define DS4_BTN_DPAD_UP     SDL_CONTROLLER_BUTTON_DPAD_UP
#define DS4_BTN_DPAD_DOWN   SDL_CONTROLLER_BUTTON_DPAD_DOWN
#define DS4_BTN_DPAD_LEFT   SDL_CONTROLLER_BUTTON_DPAD_LEFT
#define DS4_BTN_DPAD_RIGHT  SDL_CONTROLLER_BUTTON_DPAD_RIGHT

// Analog joystick dead zone (0..255 centered at 128 -> deadzone 32 around 128)
const int PAD_STICK_DEAD_ZONE = 32;
// Retry scePadOpen at most once every N frames if the pad is not yet available
const int PAD_RETRY_INTERVAL_FRAMES = 60;
static int jxDir = 0;
static int jyDir = 0;
static int ps4PadHandle = -1;
static OrbisUserServiceUserId ps4UserId1 = ORBIS_USER_SERVICE_USER_ID_INVALID;
static uint32_t prevPadButtons = 0;
static int padRetryCountdown = 0;

// Player 2 DualShock 4 state
static int jxDir2 = 0;
static int jyDir2 = 0;
static int ps4PadHandle2 = -1;
static uint32_t prevPadButtons2 = 0;
static int pad2RetryCountdown = 0;
const int PAD2_RETRY_INTERVAL_FRAMES = 120;

// Previous touchpad coordinates for relative-motion cursor emulation
static bool prevTouchValid = false;
static int prevTouchX = 0;
static int prevTouchY = 0;

static SDL_Event event;
static SDL_Point touchLocation = { 128 / 2, 128 / 2 };
static float cursorX = 64.0f;
static float cursorY = 64.0f;

static string _ps4SettingsDir = "/data/picoplay";
static string _ps4SettingsPrefix = "/data/picoplay/";
static string _ps4CartDir = "/data/picoplay/carts";
static string _ps4CustomBiosLua = 
    "cartpath = \"/data/picoplay/carts/\"\n"
    "selectbtn = \"x\"\n"
    "pausebtn = \"options\"";

static void ensure_dir(const char* path) {
    struct stat st = {0};
    if (stat(path, &st) == -1) {
        mkdir(path, 0777);
    }
}

void Host::platformCleanup() {
    // Release DualShock 4 pad handles so the pad service is not leaked
    // across app restarts / suspend-resume cycles.
    if (ps4PadHandle >= 0) {
        scePadClose(ps4PadHandle);
        ps4PadHandle = -1;
    }
    if (ps4PadHandle2 >= 0) {
        scePadClose(ps4PadHandle2);
        ps4PadHandle2 = -1;
    }
    ps4UserId1 = ORBIS_USER_SERVICE_USER_ID_INVALID;
    prevPadButtons = 0;
    prevPadButtons2 = 0;
    padRetryCountdown = 0;
    pad2RetryCountdown = 0;
}

Host::Host(int windowWidth, int windowHeight) {
    // Ensure PicoPlay internal storage paths exist on PS4 /data partition
    ensure_dir("/data");
    ensure_dir("/data/picoplay");
    ensure_dir("/data/picoplay/cdata");
    ensure_dir("/data/picoplay/carts");
    ensure_dir("/data/picoplay/states");

    setPlatformParams(
        WINDOW_SIZE_X,
        WINDOW_SIZE_Y,
        WINDOW_FLAGS,
        RENDERER_FLAGS,
        PIXEL_FORMAT,
        _ps4SettingsPrefix,
        _ps4CustomBiosLua,
        _ps4CartDir
    );
}

InputState_t Host::scanInput() {
    currKDown = 0;
    uint8_t kUp = 0;
    currKDownP2 = 0;
    uint8_t kUpP2 = 0;
    int prevJxDir = jxDir;
    int prevJyDir = jyDir;
    int prevJxDir2 = jxDir2;
    int prevJyDir2 = jyDir2;
    stretchKeyPressed = false;
    filterKeyPressed = false;
    uint8_t mouseBtnState = 0;

    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_JOYBUTTONDOWN:
                switch (event.jbutton.button) {
                    case PS4_JOY_BTN_OPTIONS:    currKDown |= P8_KEY_PAUSE; break;
                    case PS4_JOY_BTN_DPAD_LEFT:  currKDown |= P8_KEY_LEFT;  break;
                    case PS4_JOY_BTN_DPAD_RIGHT: currKDown |= P8_KEY_RIGHT; break;
                    case PS4_JOY_BTN_DPAD_UP:    currKDown |= P8_KEY_UP;    break;
                    case PS4_JOY_BTN_DPAD_DOWN:  currKDown |= P8_KEY_DOWN;  break;
                    case PS4_JOY_BTN_CROSS:      currKDown |= P8_KEY_X;     break;
                    case PS4_JOY_BTN_CIRCLE:     currKDown |= P8_KEY_O;     break;
                    case PS4_JOY_BTN_SQUARE:     currKDown |= P8_KEY_O;     break;
                    case PS4_JOY_BTN_TRIANGLE:   stretchKeyPressed = true;  break;
                    case PS4_JOY_BTN_L1:         lDown = true;              break;
                    case PS4_JOY_BTN_R1:         rDown = true;              break;
                }
                break;

            case SDL_JOYBUTTONUP:
                switch (event.jbutton.button) {
                    case PS4_JOY_BTN_OPTIONS:    kUp |= P8_KEY_PAUSE; break;
                    case PS4_JOY_BTN_DPAD_LEFT:  kUp |= P8_KEY_LEFT;  break;
                    case PS4_JOY_BTN_DPAD_RIGHT: kUp |= P8_KEY_RIGHT; break;
                    case PS4_JOY_BTN_DPAD_UP:    kUp |= P8_KEY_UP;    break;
                    case PS4_JOY_BTN_DPAD_DOWN:  kUp |= P8_KEY_DOWN;  break;
                    case PS4_JOY_BTN_CROSS:      kUp |= P8_KEY_X;     break;
                    case PS4_JOY_BTN_CIRCLE:     kUp |= P8_KEY_O;     break;
                    case PS4_JOY_BTN_SQUARE:     kUp |= P8_KEY_O;     break;
                    case PS4_JOY_BTN_L1:         lDown = false;       break;
                    case PS4_JOY_BTN_R1:         rDown = false;       break;
                }
                break;

            case SDL_CONTROLLERBUTTONDOWN:
                switch (event.cbutton.button) {
                    case DS4_BTN_OPTIONS:    currKDown |= P8_KEY_PAUSE; break;
                    case DS4_BTN_DPAD_LEFT:  currKDown |= P8_KEY_LEFT;  break;
                    case DS4_BTN_DPAD_RIGHT: currKDown |= P8_KEY_RIGHT; break;
                    case DS4_BTN_DPAD_UP:    currKDown |= P8_KEY_UP;    break;
                    case DS4_BTN_DPAD_DOWN:  currKDown |= P8_KEY_DOWN;  break;
                    case DS4_BTN_CROSS:      currKDown |= P8_KEY_X;     break;
                    case DS4_BTN_CIRCLE:     currKDown |= P8_KEY_O;     break;
                    case DS4_BTN_SQUARE:     currKDown |= P8_KEY_O;     break;
                    case DS4_BTN_TRIANGLE:   stretchKeyPressed = true;  break;
                    case DS4_BTN_L1:         lDown = true;              break;
                    case DS4_BTN_R1:         rDown = true;              break;
                }
                break;

            case SDL_CONTROLLERBUTTONUP:
                switch (event.cbutton.button) {
                    case DS4_BTN_OPTIONS:    kUp |= P8_KEY_PAUSE; break;
                    case DS4_BTN_DPAD_LEFT:  kUp |= P8_KEY_LEFT;  break;
                    case DS4_BTN_DPAD_RIGHT: kUp |= P8_KEY_RIGHT; break;
                    case DS4_BTN_DPAD_UP:    kUp |= P8_KEY_UP;    break;
                    case DS4_BTN_DPAD_DOWN:  kUp |= P8_KEY_DOWN;  break;
                    case DS4_BTN_CROSS:      kUp |= P8_KEY_X;     break;
                    case DS4_BTN_CIRCLE:     kUp |= P8_KEY_O;     break;
                    case DS4_BTN_SQUARE:     kUp |= P8_KEY_O;     break;
                    case DS4_BTN_L1:         lDown = false;       break;
                    case DS4_BTN_R1:         rDown = false;       break;
                }
                break;

            case SDL_QUIT:
                quit = 1;
                break;
        }
    }

    // Read DualShock 4 state directly via scePadReadState (guarantees analog stick & buttons work on PS4
    // without OpenOrbis SDL2's PS4_JoystickDetect calling scePadOpen on every frame)
    if (ps4PadHandle < 0) {
        static bool padInitialized = false;
        if (!padInitialized) {
            sceUserServiceInitialize(NULL);
            scePadInit();
            padInitialized = true;
        }
        // Throttle retries so we don't hammer the pad service every frame
        if (padRetryCountdown > 0) {
            padRetryCountdown--;
        } else {
            OrbisUserServiceUserId userId = ORBIS_USER_SERVICE_USER_ID_INVALID;
            if (sceUserServiceGetInitialUser(&userId) == 0 && userId != ORBIS_USER_SERVICE_USER_ID_INVALID) {
                ps4PadHandle = scePadGetHandle(userId, 0, 0);
                if (ps4PadHandle < 0) {
                    ps4PadHandle = scePadOpen(userId, 0, 0, NULL);
                }
                if (ps4PadHandle >= 0) {
                    ps4UserId1 = userId;
                }
            }
            if (ps4PadHandle < 0) {
                OrbisUserServiceLoginUserIdList userIdList;
                if (sceUserServiceGetLoginUserIdList(&userIdList) == 0) {
                    for (int i = 0; i < 4; i++) {
                        if (userIdList.userId[i] != ORBIS_USER_SERVICE_USER_ID_INVALID) {
                            ps4PadHandle = scePadGetHandle(userIdList.userId[i], 0, 0);
                            if (ps4PadHandle < 0) {
                                ps4PadHandle = scePadOpen(userIdList.userId[i], 0, 0, NULL);
                            }
                            if (ps4PadHandle >= 0) {
                                ps4UserId1 = userIdList.userId[i];
                                break;
                            }
                        }
                    }
                }
            }
            if (ps4PadHandle < 0) {
                padRetryCountdown = PAD_RETRY_INTERVAL_FRAMES;
            }
        }
    }
    if (ps4PadHandle >= 0) {
        OrbisPadData padData;
        memset(&padData, 0, sizeof(padData));
        if (scePadReadState(ps4PadHandle, &padData) == 0 && padData.connected) {
            int lx = (int)padData.leftStick.x - 128;
            int ly = (int)padData.leftStick.y - 128;
            jxDir = (lx < -PAD_STICK_DEAD_ZONE) ? -1 : ((lx > PAD_STICK_DEAD_ZONE) ? 1 : 0);
            jyDir = (ly < -PAD_STICK_DEAD_ZONE) ? -1 : ((ly > PAD_STICK_DEAD_ZONE) ? 1 : 0);

            uint32_t btns = padData.buttons;
            uint32_t justPressed = btns & ~prevPadButtons;
            uint32_t justReleased = ~btns & prevPadButtons;
            prevPadButtons = btns;

            lDown = (btns & ORBIS_PAD_BUTTON_L1) != 0;
            rDown = (btns & ORBIS_PAD_BUTTON_R1) != 0;

            if (justPressed & ORBIS_PAD_BUTTON_OPTIONS)  currKDown |= P8_KEY_PAUSE;
            if (justPressed & ORBIS_PAD_BUTTON_LEFT)     currKDown |= P8_KEY_LEFT;
            if (justPressed & ORBIS_PAD_BUTTON_RIGHT)    currKDown |= P8_KEY_RIGHT;
            if (justPressed & ORBIS_PAD_BUTTON_UP)       currKDown |= P8_KEY_UP;
            if (justPressed & ORBIS_PAD_BUTTON_DOWN)     currKDown |= P8_KEY_DOWN;
            if (justPressed & ORBIS_PAD_BUTTON_CROSS)    currKDown |= P8_KEY_X;
            if (justPressed & (ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_SQUARE)) currKDown |= P8_KEY_O;
            if (justPressed & ORBIS_PAD_BUTTON_TRIANGLE) {
                if (lDown) {
                    filterKeyPressed = true;
                } else {
                    stretchKeyPressed = true;
                }
            }

            if (justReleased & ORBIS_PAD_BUTTON_OPTIONS) kUp |= P8_KEY_PAUSE;
            if (justReleased & ORBIS_PAD_BUTTON_LEFT)    kUp |= P8_KEY_LEFT;
            if (justReleased & ORBIS_PAD_BUTTON_RIGHT)   kUp |= P8_KEY_RIGHT;
            if (justReleased & ORBIS_PAD_BUTTON_UP)      kUp |= P8_KEY_UP;
            if (justReleased & ORBIS_PAD_BUTTON_DOWN)    kUp |= P8_KEY_DOWN;
            if (justReleased & ORBIS_PAD_BUTTON_CROSS)   kUp |= P8_KEY_X;
            if (justReleased & (ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_SQUARE)) kUp |= P8_KEY_O;

            // Mouse cursor emulation via DualShock 4 Touchpad and Right Analog Stick.
            // Touchpad uses relative motion with sensitivity scaling and jitter filtering.
            if (padData.touch.fingers > 0) {
                int tx = (int)padData.touch.touch[0].x;
                int ty = (int)padData.touch.touch[0].y;
                if (prevTouchValid) {
                    int rawDx = tx - prevTouchX;
                    int rawDy = ty - prevTouchY;
                    // Jitter deadzone: ignore micro-tremors under 3 units
                    if (abs(rawDx) >= 3 || abs(rawDy) >= 3) {
                        const float TOUCH_SENSITIVITY = 2.75f;
                        float dx = ((rawDx * 127.0f) / 1919.0f) * TOUCH_SENSITIVITY;
                        float dy = ((rawDy * 127.0f) / 941.0f) * TOUCH_SENSITIVITY;
                        cursorX = std::clamp(cursorX + dx, 0.0f, 127.0f);
                        cursorY = std::clamp(cursorY + dy, 0.0f, 127.0f);
                    }
                }
                prevTouchX = tx;
                prevTouchY = ty;
                prevTouchValid = true;
            } else {
                prevTouchValid = false;
            }
            int rx = (int)padData.rightStick.x - 128;
            int ry = (int)padData.rightStick.y - 128;
            if (abs(rx) > 24) {
                cursorX = std::clamp(cursorX + (rx / 128.0f) * 2.5f, 0.0f, 127.0f);
            }
            if (abs(ry) > 24) {
                cursorY = std::clamp(cursorY + (ry / 128.0f) * 2.5f, 0.0f, 127.0f);
            }
            touchLocation.x = (int)cursorX;
            touchLocation.y = (int)cursorY;

            if ((btns & (ORBIS_PAD_BUTTON_TOUCH_PAD | ORBIS_PAD_BUTTON_R2 | ORBIS_PAD_BUTTON_R3)) || padData.analogButtons.r2 > 64) {
                mouseBtnState |= 1;
            }
            if ((btns & (ORBIS_PAD_BUTTON_L2 | ORBIS_PAD_BUTTON_L3)) || padData.analogButtons.l2 > 64) {
                mouseBtnState |= 2;
            }
        }
    }

    // Player 2 DualShock 4 detection (throttled when disconnected) & polling
    if (ps4PadHandle >= 0 && ps4PadHandle2 < 0) {
        if (pad2RetryCountdown > 0) {
            pad2RetryCountdown--;
        } else {
            OrbisUserServiceLoginUserIdList userIdList;
            if (sceUserServiceGetLoginUserIdList(&userIdList) == 0) {
                for (int i = 0; i < 4; i++) {
                    OrbisUserServiceUserId uid = userIdList.userId[i];
                    if (uid != ORBIS_USER_SERVICE_USER_ID_INVALID && uid != ps4UserId1) {
                        int h2 = scePadGetHandle(uid, 0, 0);
                        if (h2 < 0) {
                            h2 = scePadOpen(uid, 0, 0, NULL);
                        }
                        if (h2 >= 0) {
                            ps4PadHandle2 = h2;
                            prevPadButtons2 = 0;
                            break;
                        }
                    }
                }
            }
            if (ps4PadHandle2 < 0) {
                pad2RetryCountdown = PAD2_RETRY_INTERVAL_FRAMES;
            }
        }
    }

    if (ps4PadHandle2 >= 0) {
        OrbisPadData padData2;
        memset(&padData2, 0, sizeof(padData2));
        if (scePadReadState(ps4PadHandle2, &padData2) == 0 && padData2.connected) {
            int lx2 = (int)padData2.leftStick.x - 128;
            int ly2 = (int)padData2.leftStick.y - 128;
            jxDir2 = (lx2 < -PAD_STICK_DEAD_ZONE) ? -1 : ((lx2 > PAD_STICK_DEAD_ZONE) ? 1 : 0);
            jyDir2 = (ly2 < -PAD_STICK_DEAD_ZONE) ? -1 : ((ly2 > PAD_STICK_DEAD_ZONE) ? 1 : 0);

            uint32_t btns2 = padData2.buttons;
            uint32_t justPressed2 = btns2 & ~prevPadButtons2;
            uint32_t justReleased2 = ~btns2 & prevPadButtons2;
            prevPadButtons2 = btns2;

            if (justPressed2 & ORBIS_PAD_BUTTON_LEFT)   currKDownP2 |= P8_KEY_LEFT;
            if (justPressed2 & ORBIS_PAD_BUTTON_RIGHT)  currKDownP2 |= P8_KEY_RIGHT;
            if (justPressed2 & ORBIS_PAD_BUTTON_UP)     currKDownP2 |= P8_KEY_UP;
            if (justPressed2 & ORBIS_PAD_BUTTON_DOWN)   currKDownP2 |= P8_KEY_DOWN;
            if (justPressed2 & ORBIS_PAD_BUTTON_CROSS)  currKDownP2 |= P8_KEY_X;
            if (justPressed2 & (ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_SQUARE)) currKDownP2 |= P8_KEY_O;

            if (justReleased2 & ORBIS_PAD_BUTTON_LEFT)  kUpP2 |= P8_KEY_LEFT;
            if (justReleased2 & ORBIS_PAD_BUTTON_RIGHT) kUpP2 |= P8_KEY_RIGHT;
            if (justReleased2 & ORBIS_PAD_BUTTON_UP)    kUpP2 |= P8_KEY_UP;
            if (justReleased2 & ORBIS_PAD_BUTTON_DOWN)  kUpP2 |= P8_KEY_DOWN;
            if (justReleased2 & ORBIS_PAD_BUTTON_CROSS) kUpP2 |= P8_KEY_X;
            if (justReleased2 & (ORBIS_PAD_BUTTON_CIRCLE | ORBIS_PAD_BUTTON_SQUARE)) kUpP2 |= P8_KEY_O;
        } else {
            jxDir2 = 0;
            jyDir2 = 0;
            currKHeldP2 = 0;
            prevPadButtons2 = 0;
        }
    }

    // L1 + R1 + Share / Options combo to exit back to PS4 menu
    if (lDown && rDown && (currKDown & P8_KEY_PAUSE)) {
        quit = 1;
    }

    currKHeld |= currKDown;
    currKHeld &= ~kUp;

    currKHeldP2 |= currKDownP2;
    currKHeldP2 &= ~kUpP2;

    // Analog stick mapped to D-pad inputs (Player 1)
    if (jxDir > 0) {
        currKHeld |= P8_KEY_RIGHT;
        currKHeld &= ~(P8_KEY_LEFT);
        if (prevJxDir != jxDir) currKDown |= P8_KEY_RIGHT;
    } else if (jxDir < 0) {
        currKHeld |= P8_KEY_LEFT;
        currKHeld &= ~(P8_KEY_RIGHT);
        if (prevJxDir != jxDir) currKDown |= P8_KEY_LEFT;
    } else if (prevJxDir != 0) {
        currKHeld &= ~(P8_KEY_RIGHT | P8_KEY_LEFT);
        currKDown &= ~(P8_KEY_RIGHT | P8_KEY_LEFT);
    }

    if (jyDir > 0) {
        currKHeld |= P8_KEY_DOWN;
        currKHeld &= ~(P8_KEY_UP);
        if (prevJyDir != jyDir) currKDown |= P8_KEY_DOWN;
    } else if (jyDir < 0) {
        currKHeld |= P8_KEY_UP;
        currKHeld &= ~(P8_KEY_DOWN);
        if (prevJyDir != jyDir) currKDown |= P8_KEY_UP;
    } else if (prevJyDir != 0) {
        currKHeld &= ~(P8_KEY_UP | P8_KEY_DOWN);
        currKDown &= ~(P8_KEY_UP | P8_KEY_DOWN);
    }

    // Analog stick mapped to D-pad inputs (Player 2)
    if (jxDir2 > 0) {
        currKHeldP2 |= P8_KEY_RIGHT;
        currKHeldP2 &= ~(P8_KEY_LEFT);
        if (prevJxDir2 != jxDir2) currKDownP2 |= P8_KEY_RIGHT;
    } else if (jxDir2 < 0) {
        currKHeldP2 |= P8_KEY_LEFT;
        currKHeldP2 &= ~(P8_KEY_RIGHT);
        if (prevJxDir2 != jxDir2) currKDownP2 |= P8_KEY_LEFT;
    } else if (prevJxDir2 != 0) {
        currKHeldP2 &= ~(P8_KEY_RIGHT | P8_KEY_LEFT);
        currKDownP2 &= ~(P8_KEY_RIGHT | P8_KEY_LEFT);
    }

    if (jyDir2 > 0) {
        currKHeldP2 |= P8_KEY_DOWN;
        currKHeldP2 &= ~(P8_KEY_UP);
        if (prevJyDir2 != jyDir2) currKDownP2 |= P8_KEY_DOWN;
    } else if (jyDir2 < 0) {
        currKHeldP2 |= P8_KEY_UP;
        currKHeldP2 &= ~(P8_KEY_DOWN);
        if (prevJyDir2 != jyDir2) currKDownP2 |= P8_KEY_UP;
    } else if (prevJyDir2 != 0) {
        currKHeldP2 &= ~(P8_KEY_UP | P8_KEY_DOWN);
        currKDownP2 &= ~(P8_KEY_UP | P8_KEY_DOWN);
    }

    return InputState_t {
        currKDown,
        currKHeld,
        (int16_t)touchLocation.x,
        (int16_t)touchLocation.y,
        mouseBtnState,
        false,
        "",
        currKDownP2,
        currKHeldP2
    };
}

vector<string> Host::listcarts() {
    vector<string> carts;
    set<string> seenNames;
    DIR *dir;
    struct dirent *ent;

    const char* scanDirs[] = {
        _cartDirectory.c_str(),
        "/app0/carts",
        "/mnt/usb0/picoplay",
        "/mnt/usb1/picoplay"
    };

    for (const char* dirPath : scanDirs) {
        if ((dir = opendir(dirPath)) != NULL) {
            while ((ent = readdir(dir)) != NULL) {
                if (ent->d_name[0] == '.') continue;
                string name = ent->d_name;
                if (isCartFile(name) && seenNames.find(name) == seenNames.end()) {
                    seenNames.insert(name);
                    carts.push_back(string(dirPath) + "/" + name);
                }
            }
            closedir(dir);
        }
    }

    return carts;
}

std::vector<std::string> Host::listdirs() {
    std::vector<std::string> dirs;
    DIR *dir;
    struct dirent *ent;

    if ((dir = opendir(_cartDirectory.c_str())) != NULL) {
        while ((ent = readdir(dir)) != NULL) {
            if (ent->d_name[0] == '.') continue;
            if (ent->d_type == DT_DIR) {
                dirs.push_back(ent->d_name);
            }
        }
        closedir(dir);
    }

    return dirs;
}
