#pragma once

#include <windows.h>
#include "rasmkey.h"

struct KeyEvent {
    uint32_t kind = RASMKEY_FINISH;
    uint32_t value = 0;
    uint32_t layer = RASMKEY_BASE;
    bool undo = false;
};

inline bool KeyPressed(int key) {
    return (GetKeyState(key) & 0x8000) != 0;
}

inline char QwertyKey(LPARAM flags) {
    constexpr char top[] = "qwertyuiop";
    constexpr char home[] = "asdfghjkl";
    constexpr char bottom[] = "zxcvbnm";
    if ((flags & (1L << 24)) != 0) {
        return 0;
    }
    const auto scan = static_cast<unsigned>((flags >> 16) & 0xff);
    if (scan >= 0x10 && scan <= 0x19) {
        return top[scan - 0x10];
    }
    if (scan >= 0x1e && scan <= 0x26) {
        return home[scan - 0x1e];
    }
    if (scan >= 0x2c && scan <= 0x32) {
        return bottom[scan - 0x2c];
    }
    switch (scan) {
    case 0x27: return ';';
    case 0x33: return ',';
    case 0x35: return '/';
    default: return 0;
    }
}

inline KeyEvent ReadKey(WPARAM virtual_key, LPARAM flags, size_t candidates) {
    const bool shift = KeyPressed(VK_SHIFT);
    const bool alternate = KeyPressed(VK_RMENU);
    const bool control = KeyPressed(VK_CONTROL);
    const bool system = KeyPressed(VK_LWIN) || KeyPressed(VK_RWIN);
    const auto key = static_cast<uint32_t>(QwertyKey(flags));
    if (system || KeyPressed(VK_LMENU) || (control && !alternate)) {
        return {RASMKEY_FINISH, 0, RASMKEY_BASE, control && !system &&
            !KeyPressed(VK_MENU) && !shift && virtual_key == 'Z'};
    }
    if (alternate) {
        if (!shift && (key == 'a' || key == 'i' || key == 'u' || key == 'x')) {
            return {RASMKEY_KEY, key, RASMKEY_ALTERNATE};
        }
        return {};
    }
    if (!shift && virtual_key >= '1' && virtual_key <= '9' &&
        virtual_key - '1' < candidates) {
        return {RASMKEY_SELECT_CANDIDATE, static_cast<uint32_t>(virtual_key - '1')};
    }
    switch (virtual_key) {
    case VK_SPACE: return {RASMKEY_SPACE};
    case VK_BACK: return {RASMKEY_BACKSPACE};
    case VK_ESCAPE: return {RASMKEY_CANCEL};
    default: break;
    }
    if ((key >= 'a' && key <= 'z') || (!shift && (key == ',' || key == ';')) ||
        (shift && key == '/')) {
        const auto layer = static_cast<uint32_t>(shift ? RASMKEY_SHIFT : RASMKEY_BASE);
        return {RASMKEY_KEY, key, layer};
    }
    return {};
}
