#pragma once

#include "core/Types.h"
#include <string_view>

namespace ftg::input {

class HotkeyManager {
public:
    static constexpr int kPaletteHotkeyId = 1;
    static constexpr int kConvertHotkeyId = 2;

    [[nodiscard]] static HotkeyBinding ParseHotkey(std::wstring_view text);
    bool RegisterAll(HWND hwnd, const AppConfig& cfg);
    void UnregisterAll(HWND hwnd);
};

} // namespace ftg::input
