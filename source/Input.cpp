#include <algorithm>

#include "Input.h"
#include "hostVmShared.h"
#include "PicoRam.h"

Input::Input(PicoRam* memory):
    _currentKDown(0),
    _currentKHeld(0),
    _currentKDownP2(0),
    _currentKHeldP2(0),
    _mouseX(0),
    _mouseY(0),
    _mouseBtnState(0),
    _kbDown(false),
    _kbKey("")
{
    _memory = memory;

    std::fill(_framesHeld, _framesHeld + 8, 0);
    std::fill(_framesHeldP2, _framesHeldP2 + 8, 0);
}

void Input::SetState(uint8_t kdown, uint8_t kheld, uint8_t kdownP2, uint8_t kheldP2){
    _currentKDown = kdown;
    _currentKHeld = kheld;
    _currentKDownP2 = kdownP2 & 0x3F;
    _currentKHeldP2 = kheldP2 & 0x3F;

    //key 6 (PAUSE MENU) only fires for one frame, even if held
    if ((_currentKHeld & BITMASK(6)) && !(_currentKDown & BITMASK(6))) {
        _currentKHeld = _currentKHeld & ~(BITMASK(6));
    }
    //memory only stores buttons 0-5, not 6 or 7
    _memory->hwState.buttonStates[0] = kheld & 0x3F;
    _memory->hwState.buttonStates[1] = _currentKHeldP2;

    uint8_t repeatDelay = _memory->hwState.btnpRepeatDelay == 0 
        ? 15 
        : _memory->hwState.btnpRepeatDelay;

    if (repeatDelay == 255){
        return;
    }

    uint8_t repeatInterval = _memory->hwState.btnpRepeatInterval == 0 
        ? 4 
        : _memory->hwState.btnpRepeatInterval;
    if (repeatInterval == 0) repeatInterval = 1;

    for (int i = 0; i < 7; i ++) {
        bool down = BITMASK(i) & kheld;

        _framesHeld[i] = down ? _framesHeld[i] + 1 : 0;
        if (_framesHeld[i] > 60000) _framesHeld[i] = repeatDelay;

        //update kdown to be true if held for 15 frames, then every 4th after that.
        //from wiki:
        //btnp() implements a keyboard-like repeat mechanism: if the player holds 
        //the button for 15 frames, it registers as on again for one frame, then 
        //again every four frames after that. The frame counter resets when the 
        //player releases the button. 

        bool repeatPressed = (_framesHeld[i] >= repeatDelay) &&
                             ((_framesHeld[i] - repeatDelay) % repeatInterval == 0);

        if (repeatPressed) {
            _currentKDown = _currentKDown | BITMASK(i);
        }
    }

    // Player 2 repeat tracking (buttons 0-5)
    for (int i = 0; i < 6; i++) {
        bool downP2 = BITMASK(i) & _currentKHeldP2;

        _framesHeldP2[i] = downP2 ? _framesHeldP2[i] + 1 : 0;
        if (_framesHeldP2[i] > 60000) _framesHeldP2[i] = repeatDelay;

        bool repeatPressedP2 = (_framesHeldP2[i] >= repeatDelay) &&
                               ((_framesHeldP2[i] - repeatDelay) % repeatInterval == 0);

        if (repeatPressedP2) {
            _currentKDownP2 = _currentKDownP2 | BITMASK(i);
        }
    }
}

void Input::SetMouse(int16_t mouseX, int16_t mouseY, uint8_t mouseBtnState){
    _mouseX = mouseX;
    _mouseY = mouseY;
    _mouseBtnState = mouseBtnState;
}

void Input::SetKeyboard(bool kbDown, std::string kbKey){
	_kbDown = kbDown;
	_kbKey = kbKey;
}

uint16_t Input::btn(){
    return (uint16_t)(_currentKHeld & 0x3F) | ((uint16_t)(_currentKHeldP2 & 0x3F) << 8);
}

uint16_t Input::btnp(){
    return (uint16_t)(_currentKDown & 0x3F) | ((uint16_t)(_currentKDownP2 & 0x3F) << 8);
}

bool Input::btn(uint8_t i){
    if (i >= 8) return false;
    return (BITMASK(i) & _currentKHeld) != 0;
}

bool Input::btnp(uint8_t i){
    if (i >= 8) return false;
    return (BITMASK(i) & _currentKDown) != 0;
}

bool Input::btn(uint8_t i, uint8_t p){
    if (p == 0) return btn(i);
    if (p == 1 && i < 6) return (BITMASK(i) & _currentKHeldP2) != 0;
    return false;
}

bool Input::btnp(uint8_t i, uint8_t p){
    if (p == 0) return btnp(i);
    if (p == 1 && i < 6) return (BITMASK(i) & _currentKDownP2) != 0;
    return false;
}

int16_t Input::getMouseX() {
    return _mouseX;
}

int16_t Input::getMouseY() {
    return _mouseY;
}

uint8_t Input::getMouseBtnState() {
    return _mouseBtnState;
}

bool Input::getKeyDown() {
    return _kbDown;
}

const char* Input::getKey() {
    // Found this bug in Terra
    // PICO-8 behavior: stat(31) appears to consume the key from the buffer
    // After reading, stat(30) should return false until next key press
    _kbDown = false;
    return _kbKey.c_str();
}

