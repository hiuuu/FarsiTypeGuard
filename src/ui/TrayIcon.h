#pragma once

#include "core/Types.h"
#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <shellapi.h>
#include <string>

namespace ftg::ui {

enum TrayMenuCommand : UINT {
    IDM_OPEN_PALETTE = 1001,
    IDM_CONVERT_SELECTION = 1002,
    IDM_SWITCH_LANGUAGE = 1003,
    IDM_TOGGLE_CARET_IND = 1004,
    IDM_TOGGLE_AUDIO_CUE = 1005,
    IDM_TOGGLE_CAPS_SWITCH = 1006,
    IDM_LAYOUT_AUTO = 1007,
    IDM_LAYOUT_STANDARD = 1008,
    IDM_LAYOUT_LEGACY = 1009,
    IDM_TOGGLE_STARTUP = 1010,
    IDM_OPEN_HELP = 1011,
    IDM_OPEN_DONATE = 1012,
    IDM_OPEN_SETTINGS_JSON = 1013,
    IDM_EXIT = 1014
};

class TrayIcon {
public:
    TrayIcon() = default;
    ~TrayIcon();

    TrayIcon(const TrayIcon&) = delete;
    TrayIcon& operator=(const TrayIcon&) = delete;

    bool Initialize(HWND ownerHwnd, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory);
    void Shutdown();

    void UpdateIndicator(const DetectedLanguage& lang);
    void ShowContextMenu(const AppConfig& cfg, bool startupEnabled);

private:
    HICON RenderBadgeIcon(const std::wstring& text, D2D1_COLOR_F bgColor, int sizePx);

    HWND m_ownerHwnd = nullptr;
    ID2D1Factory* m_d2dFactory = nullptr;
    IDWriteFactory* m_dwriteFactory = nullptr;
    ID2D1DCRenderTarget* m_dcTarget = nullptr;
    IDWriteTextFormat* m_textFormat = nullptr;

    NOTIFYICONDATAW m_nid{};
    bool m_added = false;
    HICON m_iconFa = nullptr;
    HICON m_iconEn = nullptr;
    HICON m_iconOther = nullptr;
    std::wstring m_lastBadge;
};

} // namespace ftg::ui
