#include "input/HotkeyManager.h"
#include "core/StringUtils.h"
#include <sstream>

namespace ftg::input {

namespace {

UINT ParseKeyToken(std::wstring_view token) {
    const std::wstring upper = ftg::core::ToUpperAscii(ftg::core::Trim(token));
    if (upper.empty()) return 0;

    if (upper.size() == 1) {
        const wchar_t c = upper[0];
        if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) {
            return static_cast<UINT>(c);
        }
    }

    if (upper == L"SPACE") return VK_SPACE;
    if (upper == L"PAUSE" || upper == L"BREAK") return VK_PAUSE;
    if (upper == L"SCROLL" || upper == L"SCROLLLOCK") return VK_SCROLL;
    if (upper == L"INSERT") return VK_INSERT;
    if (upper == L"DELETE" || upper == L"DEL") return VK_DELETE;
    if (upper == L"HOME") return VK_HOME;
    if (upper == L"END") return VK_END;
    if (upper == L"TAB") return VK_TAB;
    if (upper == L"ENTER" || upper == L"RETURN") return VK_RETURN;
    if (upper == L"ESC" || upper == L"ESCAPE") return VK_ESCAPE;
    if (upper == L"OEM_3" || upper == L"GRAVE" || upper == L"`") return VK_OEM_3;

    if (upper.size() >= 2 && upper[0] == L'F') {
        const int fnum = _wtoi(upper.substr(1).c_str());
        if (fnum >= 1 && fnum <= 24) {
            return static_cast<UINT>(VK_F1 + (fnum - 1));
        }
    }
    return 0;
}

} // namespace

HotkeyBinding HotkeyManager::ParseHotkey(std::wstring_view text) {
    HotkeyBinding out;
    std::wstring str(text);
    std::wstringstream ss(str);
    std::wstring part;

    while (std::getline(ss, part, L'+')) {
        const std::wstring upper = ftg::core::ToUpperAscii(ftg::core::Trim(part));
        if (upper.empty()) continue;

        if (upper == L"CTRL" || upper == L"CONTROL") {
            out.modifiers |= MOD_CONTROL;
        } else if (upper == L"ALT" || upper == L"MENU") {
            out.modifiers |= MOD_ALT;
        } else if (upper == L"SHIFT") {
            out.modifiers |= MOD_SHIFT;
        } else if (upper == L"WIN" || upper == L"WINDOWS" || upper == L"SUPER") {
            out.modifiers |= MOD_WIN;
        } else {
            out.vk = ParseKeyToken(upper);
        }
    }

    out.valid = (out.vk != 0);
    if (out.valid) {
        out.modifiers |= MOD_NOREPEAT;
    }
    return out;
}

bool HotkeyManager::RegisterAll(HWND hwnd, const AppConfig& cfg) {
    UnregisterAll(hwnd);

    bool ok = true;
    const HotkeyBinding palette = ParseHotkey(cfg.paletteHotkey);
    if (palette.valid) {
        if (!RegisterHotKey(hwnd, kPaletteHotkeyId, palette.modifiers, palette.vk)) {
            ok = false;
        }
    }

    const HotkeyBinding convert = ParseHotkey(cfg.convertHotkey);
    if (convert.valid) {
        if (!RegisterHotKey(hwnd, kConvertHotkeyId, convert.modifiers, convert.vk)) {
            ok = false;
        }
    }
    return ok;
}

void HotkeyManager::UnregisterAll(HWND hwnd) {
    if (!hwnd) return;
    UnregisterHotKey(hwnd, kPaletteHotkeyId);
    UnregisterHotKey(hwnd, kConvertHotkeyId);
}

} // namespace ftg::input
