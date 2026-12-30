#pragma once

#include <cstdint>
#include <linux/input-event-codes.h>

namespace g102::core {

// Map USB HID Keyboard/Keypad usage (Page 0x07) to Linux evdev KEY_* code.
inline uint16_t hidKeyToLinuxKey(uint16_t hidUsage) {
    switch (hidUsage) {
        case 0x04: return KEY_A;
        case 0x05: return KEY_B;
        case 0x06: return KEY_C;
        case 0x07: return KEY_D;
        case 0x08: return KEY_E;
        case 0x09: return KEY_F;
        case 0x0A: return KEY_G;
        case 0x0B: return KEY_H;
        case 0x0C: return KEY_I;
        case 0x0D: return KEY_J;
        case 0x0E: return KEY_K;
        case 0x0F: return KEY_L;
        case 0x10: return KEY_M;
        case 0x11: return KEY_N;
        case 0x12: return KEY_O;
        case 0x13: return KEY_P;
        case 0x14: return KEY_Q;
        case 0x15: return KEY_R;
        case 0x16: return KEY_S;
        case 0x17: return KEY_T;
        case 0x18: return KEY_U;
        case 0x19: return KEY_V;
        case 0x1A: return KEY_W;
        case 0x1B: return KEY_X;
        case 0x1C: return KEY_Y;
        case 0x1D: return KEY_Z;
        case 0x1E: return KEY_1;
        case 0x1F: return KEY_2;
        case 0x20: return KEY_3;
        case 0x21: return KEY_4;
        case 0x22: return KEY_5;
        case 0x23: return KEY_6;
        case 0x24: return KEY_7;
        case 0x25: return KEY_8;
        case 0x26: return KEY_9;
        case 0x27: return KEY_0;
        case 0x28: return KEY_ENTER;
        case 0x29: return KEY_ESC;
        case 0x2A: return KEY_BACKSPACE;
        case 0x2B: return KEY_TAB;
        case 0x2C: return KEY_SPACE;
        case 0x2D: return KEY_MINUS;
        case 0x2E: return KEY_EQUAL;
        case 0x2F: return KEY_LEFTBRACE;
        case 0x30: return KEY_RIGHTBRACE;
        case 0x31: return KEY_BACKSLASH;
        case 0x33: return KEY_SEMICOLON;
        case 0x34: return KEY_APOSTROPHE;
        case 0x35: return KEY_GRAVE;
        case 0x36: return KEY_COMMA;
        case 0x37: return KEY_DOT;
        case 0x38: return KEY_SLASH;
        case 0x39: return KEY_CAPSLOCK;
        case 0x3A: return KEY_F1;
        case 0x3B: return KEY_F2;
        case 0x3C: return KEY_F3;
        case 0x3D: return KEY_F4;
        case 0x3E: return KEY_F5;
        case 0x3F: return KEY_F6;
        case 0x40: return KEY_F7;
        case 0x41: return KEY_F8;
        case 0x42: return KEY_F9;
        case 0x43: return KEY_F10;
        case 0x44: return KEY_F11;
        case 0x45: return KEY_F12;
        case 0x49: return KEY_INSERT;
        case 0x4A: return KEY_HOME;
        case 0x4B: return KEY_PAGEUP;
        case 0x4C: return KEY_DELETE;
        case 0x4D: return KEY_END;
        case 0x4E: return KEY_PAGEDOWN;
        case 0x4F: return KEY_RIGHT;
        case 0x50: return KEY_LEFT;
        case 0x51: return KEY_DOWN;
        case 0x52: return KEY_UP;
        case 0xE0: return KEY_LEFTCTRL;
        case 0xE1: return KEY_LEFTSHIFT;
        case 0xE2: return KEY_LEFTALT;
        case 0xE3: return KEY_LEFTMETA;
        case 0xE4: return KEY_RIGHTCTRL;
        case 0xE5: return KEY_RIGHTSHIFT;
        case 0xE6: return KEY_RIGHTALT;
        case 0xE7: return KEY_RIGHTMETA;
        default: return 0;
    }
}

// Map USB HID Consumer Control usage (Page 0x0C) to Linux evdev KEY_* code.
inline uint16_t hidMediaToLinuxKey(uint16_t consumerUsage) {
    switch (consumerUsage) {
        case 0x00CD: return KEY_PLAYPAUSE;
        case 0x00B5: return KEY_NEXTSONG;
        case 0x00B6: return KEY_PREVIOUSSONG;
        case 0x00E2: return KEY_MUTE;
        case 0x00E9: return KEY_VOLUMEUP;
        case 0x00EA: return KEY_VOLUMEDOWN;
        default: return 0;
    }
}

// Map logical mouse button (1..5) to Linux evdev BTN_* code.
inline uint16_t mouseButtonToLinuxCode(uint16_t btn) {
    switch (btn) {
        case 1: return BTN_LEFT;
        case 2: return BTN_RIGHT;
        case 3: return BTN_MIDDLE;
        case 4: return BTN_SIDE;
        case 5: return BTN_EXTRA;
        default: return 0;
    }
}

// Map Linux evdev mouse button code to G102 logical button index (0..4), or -1 if unknown.
inline int linuxButtonToSlotIndex(uint16_t code) {
    switch (code) {
        case BTN_LEFT: return 0;
        case BTN_RIGHT: return 1;
        case BTN_MIDDLE: return 2;
        case BTN_SIDE: return 3;
        case BTN_EXTRA: return 4;
        default: return -1;
    }
}

} // namespace g102::core
