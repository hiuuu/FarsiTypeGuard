#include "ui/TrayIcon.h"
#include <shellapi.h>
#include <vector>

namespace ftg::ui {

namespace {

std::wstring JoinShortcuts(const std::vector<std::wstring>& parts) {
    std::wstring out;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (parts[i].empty()) continue;
        if (!out.empty()) out += L" / ";
        out += parts[i];
    }
    return out;
}

std::wstring FormatMenuItem(std::wstring_view label, std::wstring_view accel) {
    std::wstring out(label);
    if (!accel.empty()) {
        out.push_back(L'\t');
        out.append(accel);
    }
    return out;
}

} // namespace

TrayIcon::~TrayIcon() {
    Shutdown();
}

bool TrayIcon::Initialize(HWND ownerHwnd, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory) {
    m_ownerHwnd = ownerHwnd;
    m_d2dFactory = d2dFactory;
    m_dwriteFactory = dwriteFactory;

    const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f);
    m_d2dFactory->CreateDCRenderTarget(&props, &m_dcTarget);

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 10.5f, L"fa-IR", &m_textFormat);
    if (m_textFormat) {
        m_textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_textFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }

    const UINT dpi = GetDpiForWindow(ownerHwnd);
    const int iconSize = GetSystemMetricsForDpi(SM_CXSMICON, dpi > 0 ? dpi : 96);
    m_iconFa = RenderBadgeIcon(L"\u0641\u0627", D2D1::ColorF(0x10B981, 1.0f), iconSize);
    m_iconEn = RenderBadgeIcon(L"EN", D2D1::ColorF(0x0EA5E9, 1.0f), iconSize);

    m_nid = {};
    m_nid.cbSize = sizeof(m_nid);
    m_nid.hWnd = ownerHwnd;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    m_nid.uCallbackMessage = WM_APP_TRAY_ICON;
    m_nid.hIcon = m_iconEn ? m_iconEn : LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(m_nid.szTip, L"FarsiTypeGuard - EN");

    m_added = (Shell_NotifyIconW(NIM_ADD, &m_nid) != FALSE);
    if (m_added) {
        m_nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &m_nid);
    }
    return m_added;
}

void TrayIcon::Shutdown() {
    if (m_added) {
        Shell_NotifyIconW(NIM_DELETE, &m_nid);
        m_added = false;
    }
    if (m_iconFa) { DestroyIcon(m_iconFa); m_iconFa = nullptr; }
    if (m_iconEn) { DestroyIcon(m_iconEn); m_iconEn = nullptr; }
    if (m_iconOther) { DestroyIcon(m_iconOther); m_iconOther = nullptr; }
    if (m_textFormat) { m_textFormat->Release(); m_textFormat = nullptr; }
    if (m_dcTarget) { m_dcTarget->Release(); m_dcTarget = nullptr; }
}

HICON TrayIcon::RenderBadgeIcon(const std::wstring& text, D2D1_COLOR_F bgColor, int sizePx) {
    if (!m_dcTarget || !m_textFormat || sizePx <= 0) return nullptr;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = sizePx;
    bmi.bmiHeader.biHeight = -sizePx;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);
    void* bits = nullptr;
    HBITMAP colorBmp = CreateDIBSection(screenDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP maskBmp = CreateBitmap(sizePx, sizePx, 1, 1, nullptr);

    HICON result = nullptr;
    if (colorBmp && maskBmp) {
        HGDIOBJ oldBmp = SelectObject(memDc, colorBmp);
        const RECT rc{0, 0, sizePx, sizePx};
        m_dcTarget->SetDpi(96.0f, 96.0f);
        if (SUCCEEDED(m_dcTarget->BindDC(memDc, &rc))) {
            const float fSize = static_cast<float>(sizePx);
            m_dcTarget->BeginDraw();
            m_dcTarget->Clear(D2D1::ColorF(0, 0.0f));

            ID2D1SolidColorBrush* bgBrush = nullptr;
            ID2D1SolidColorBrush* fgBrush = nullptr;
            m_dcTarget->CreateSolidColorBrush(bgColor, &bgBrush);
            m_dcTarget->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &fgBrush);

            if (bgBrush) {
                m_dcTarget->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, fSize - 0.5f, fSize - 0.5f), fSize * 0.24f, fSize * 0.24f),
                    bgBrush);
            }
            if (fgBrush) {
                m_dcTarget->DrawTextW(
                    text.c_str(), static_cast<UINT32>(text.size()),
                    m_textFormat,
                    D2D1::RectF(0.0f, -0.5f, fSize, fSize),
                    fgBrush);
            }
            if (bgBrush) bgBrush->Release();
            if (fgBrush) fgBrush->Release();
            m_dcTarget->EndDraw();
        }
        SelectObject(memDc, oldBmp);

        ICONINFO ii{};
        ii.fIcon = TRUE;
        ii.hbmMask = maskBmp;
        ii.hbmColor = colorBmp;
        result = CreateIconIndirect(&ii);
    }

    if (colorBmp) DeleteObject(colorBmp);
    if (maskBmp) DeleteObject(maskBmp);
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);
    return result;
}

void TrayIcon::UpdateIndicator(const DetectedLanguage& lang) {
    if (!m_added) return;
    const std::wstring key = lang.badgeText + L"#" + std::to_wstring(static_cast<int>(lang.persianVariant));
    if (key == m_lastBadge) return;
    m_lastBadge = key;

    HICON targetIcon = m_iconEn;
    std::wstring tip = L"FarsiTypeGuard - ";
    if (lang.category == LangCategory::Persian) {
        targetIcon = m_iconFa;
        tip += (lang.persianVariant == PersianLayoutVariant::Legacy)
            ? L"FA (Persian Legacy)"
            : L"FA (Persian Standard)";
    } else if (lang.category == LangCategory::English) {
        targetIcon = m_iconEn;
        tip += L"EN (English)";
    } else {
        if (m_iconOther) {
            DestroyIcon(m_iconOther);
            m_iconOther = nullptr;
        }
        const UINT dpi = GetDpiForWindow(m_ownerHwnd);
        const int iconSize = GetSystemMetricsForDpi(SM_CXSMICON, dpi > 0 ? dpi : 96);
        m_iconOther = RenderBadgeIcon(lang.badgeText, D2D1::ColorF(0x64748B, 1.0f), iconSize);
        targetIcon = m_iconOther ? m_iconOther : m_iconEn;
        tip += lang.shortCode;
    }

    m_nid.uFlags = NIF_ICON | NIF_TIP;
    m_nid.hIcon = targetIcon;
    wcsncpy_s(m_nid.szTip, tip.c_str(), _TRUNCATE);
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void TrayIcon::ShowContextMenu(const AppConfig& cfg, bool startupEnabled) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    std::vector<std::wstring> paletteShortcuts;
    if (cfg.rightCtrlTapPalette) paletteShortcuts.push_back(L"Right Ctrl");
    if (cfg.altCapsPalette) paletteShortcuts.push_back(L"Alt+Caps");
    if (!cfg.paletteHotkey.empty()) paletteShortcuts.push_back(cfg.paletteHotkey);

    std::vector<std::wstring> convertShortcuts;
    if (cfg.ctrlCapsConvert) convertShortcuts.push_back(L"Ctrl+Caps");
    if (!cfg.convertHotkey.empty()) convertShortcuts.push_back(cfg.convertHotkey);

    const std::wstring switchShortcut = cfg.capsLockSwitchEnabled
        ? L"Caps Lock"
        : L"Alt+Shift / Win+Space";

    const std::wstring openPaletteText = FormatMenuItem(L"Open Character Palette", JoinShortcuts(paletteShortcuts));
    const std::wstring convertText = FormatMenuItem(L"Convert Selection (FA \u2194 EN)", JoinShortcuts(convertShortcuts));
    const std::wstring switchText = FormatMenuItem(L"Switch Language (FA \u2194 EN)", switchShortcut);

    AppendMenuW(menu, MF_STRING, IDM_OPEN_PALETTE, openPaletteText.c_str());
    AppendMenuW(menu, MF_STRING, IDM_CONVERT_SELECTION, convertText.c_str());
    AppendMenuW(menu, MF_STRING, IDM_SWITCH_LANGUAGE, switchText.c_str());
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | (cfg.caretIndicatorEnabled ? MF_CHECKED : 0),
                IDM_TOGGLE_CARET_IND, L"Caret Visual Indicator");
    AppendMenuW(menu, MF_STRING | (cfg.audioOnTypingStart ? MF_CHECKED : 0),
                IDM_TOGGLE_AUDIO_CUE, L"Typing-Start Audio Cue");
    AppendMenuW(menu, MF_STRING | (cfg.capsLockSwitchEnabled ? MF_CHECKED : 0),
                IDM_TOGGLE_CAPS_SWITCH, L"Caps Lock Language Switch");

    HMENU layoutMenu = CreatePopupMenu();
    AppendMenuW(layoutMenu, MF_STRING | (cfg.layoutMode == LayoutModeSetting::Auto ? MF_CHECKED : 0),
                IDM_LAYOUT_AUTO, L"Auto");
    AppendMenuW(layoutMenu, MF_STRING | (cfg.layoutMode == LayoutModeSetting::Standard ? MF_CHECKED : 0),
                IDM_LAYOUT_STANDARD, L"Persian Standard (KBDFAR / 00050429)");
    AppendMenuW(layoutMenu, MF_STRING | (cfg.layoutMode == LayoutModeSetting::Legacy ? MF_CHECKED : 0),
                IDM_LAYOUT_LEGACY, L"Persian Legacy (KBDFA / 00000429)");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(layoutMenu), L"Keyboard Layout Mode");

    AppendMenuW(menu, MF_STRING | (startupEnabled ? MF_CHECKED : 0),
                IDM_TOGGLE_STARTUP, L"Run on Windows Startup");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, IDM_OPEN_HELP, L"Help & Shortcuts...\t?");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_DONATE, L"Support / Donate \u2665");
    AppendMenuW(menu, MF_STRING, IDM_OPEN_SETTINGS_JSON, L"Open Settings (config.json)");
    AppendMenuW(menu, MF_STRING, IDM_EXIT, L"Exit");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(m_ownerHwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, m_ownerHwnd, nullptr);
    PostMessageW(m_ownerHwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

} // namespace ftg::ui
