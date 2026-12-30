#pragma once

#include <windows.h>
#include <cstdint>
#include <string>

namespace ftg {

enum class LangCategory {
    Unknown = 0,
    Persian,
    English,
    Other
};

enum class PersianLayoutVariant {
    Unknown = 0,
    Standard, // KBDFAR.DLL / ISIRI 9147 / KLID 00050429
    Legacy    // KBDFA.DLL / KLID 00000429
};

enum class LayoutModeSetting {
    Auto = 0,
    Standard,
    Legacy
};

struct DetectedLanguage {
    HKL hkl = nullptr;
    HWND focusHwnd = nullptr;
    DWORD focusThreadId = 0;
    LangCategory category = LangCategory::Unknown;
    PersianLayoutVariant persianVariant = PersianLayoutVariant::Unknown;
    std::wstring shortCode; // "FA", "EN", or 2-letter ISO code
    std::wstring badgeText; // L"فا", L"EN", etc.
};

enum class CaretSource {
    None = 0,
    GuiThreadInfo,
    UIAutomation,
    Msaa,
    LastClickAnchor,
    CursorFallback
};

struct CaretPosition {
    RECT rect{};
    CaretSource source = CaretSource::None;
    UINT dpi = 96;
    bool valid = false;
};

struct HotkeyBinding {
    UINT modifiers = 0; // MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_WIN
    UINT vk = 0;
    bool valid = false;
};

struct AppConfig {
    // Ergonomic Caps Lock family + Tap-only Right Ctrl hotkeys
    bool capsLockSwitchEnabled = true;
    bool ctrlCapsConvert = true;
    bool altCapsPalette = true;
    bool rightCtrlTapPalette = true;

    // Optional custom RegisterHotKey fallback / secondary shortcuts
    std::wstring paletteHotkey;
    std::wstring convertHotkey = L"Pause";

    // Visual caret indicator pill
    bool caretIndicatorEnabled = true;
    int caretFadeDelayMs = 1600;

    // Granular typing-start audio cue
    bool audioOnTypingStart = true;
    bool audioOnFocusChange = false;
    bool audioOnLanguageSwitch = false;
    int typingIdleThresholdMs = 5000;
    double audioVolume = 0.25;

    // Layout & conversion behavior
    LayoutModeSetting layoutMode = LayoutModeSetting::Auto;
    bool convertNormalizedRialToR = true;
    bool autoSwitchLayoutAfterConvert = true;
    bool autoHidePaletteOnInsert = true;
    bool runElevatedStartupTask = true;
    bool hasSeenHelp = false;
};

/// Custom window messages shared across modules.
constexpr UINT WM_APP_TRAY_ICON        = WM_APP + 1;
constexpr UINT WM_APP_FOCUS_OR_LAYOUT  = WM_APP + 2;
constexpr UINT WM_APP_KEY_ACTIVITY     = WM_APP + 3;
constexpr UINT WM_APP_DISMISS_PALETTE  = WM_APP + 4;
constexpr UINT WM_APP_TRIGGER_CONVERT  = WM_APP + 5;
constexpr UINT WM_APP_CONFIG_RELOADED  = WM_APP + 6;
constexpr UINT WM_APP_PALETTE_ACTION   = WM_APP + 7;
constexpr UINT WM_APP_PALETTE_KEY      = WM_APP + 8;
constexpr UINT WM_APP_SWITCH_LANGUAGE  = WM_APP + 9;
constexpr UINT WM_APP_TOGGLE_PALETTE   = WM_APP + 10;
constexpr UINT WM_APP_OPEN_HELP        = WM_APP + 11;
constexpr UINT WM_APP_OS_LANG_SWITCH   = WM_APP + 12;
constexpr UINT WM_APP_OPEN_DONATE      = WM_APP + 13;

/// Magic dwExtraInfo tag used to distinguish FarsiTypeGuard's SendInput events inside WH_KEYBOARD_LL.
constexpr ULONG_PTR kInjectedExtraInfoMagic = 0x46544731ULL; // 'FTG1'

} // namespace ftg
