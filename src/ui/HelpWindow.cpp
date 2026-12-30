#include "ui/HelpWindow.h"
#include <dwmapi.h>
#include <shellapi.h>
#include <windowsx.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <sstream>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

namespace ftg::ui {

namespace {

constexpr wchar_t kHelpClassName[] = L"FarsiTypeGuard_HelpWindow";
constexpr wchar_t kTrc20Address[] = L"TF5KYwqDXHGTa7QKPxAS5xtfVjX3dMwQwz";
constexpr wchar_t kErc20Address[] = L"0x2C88B04f6457B06e01B6Ce8150Ad79b784c9DC08";
constexpr wchar_t kGitHubRepoUrl[] = L"https://github.com/hiuuu/FarsiTypeGuard";
constexpr wchar_t kWebsiteUrl[] = L"https://hiuuu.github.io";
constexpr wchar_t kDonateUrl[] = L"https://hiuuu.github.io/#donate";

std::wstring JoinParts(const std::vector<std::wstring>& parts) {
    std::wstring out;
    for (const auto& p : parts) {
        if (p.empty()) continue;
        if (!out.empty()) out += L"  /  ";
        out += p;
    }
    return out;
}

bool CopyUnicodeToClipboard(HWND owner, std::wstring_view text) {
    if (!OpenClipboard(owner)) return false;
    EmptyClipboard();

    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hMem) {
        CloseClipboard();
        return false;
    }
    void* dst = GlobalLock(hMem);
    if (!dst) {
        GlobalFree(hMem);
        CloseClipboard();
        return false;
    }
    std::memcpy(dst, text.data(), text.size() * sizeof(wchar_t));
    static_cast<wchar_t*>(dst)[text.size()] = L'\0';
    GlobalUnlock(hMem);

    if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
        GlobalFree(hMem);
        CloseClipboard();
        return false;
    }
    CloseClipboard();
    return true;
}

} // namespace

HelpWindow::~HelpWindow() {
    Close();
}

void HelpWindow::Initialize(
    HINSTANCE hInstance,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    OpenConfigCallback onOpenConfig) {
    m_hInstance = hInstance;
    m_d2dFactory = d2dFactory;
    m_dwriteFactory = dwriteFactory;
    m_onOpenConfig = std::move(onOpenConfig);
}

bool HelpWindow::IsOpen() const noexcept {
    return m_hwnd != nullptr && IsWindowVisible(m_hwnd);
}

void HelpWindow::BuildButtons() {
    m_buttons.clear();

    // Always-visible header & footer controls
    m_buttons.push_back({
        D2D1::RectF(kWidthDip - 40.0f, 11.0f, kWidthDip - 14.0f, 35.0f),
        L"\u2715", ButtonAction::Close, ButtonStyle::Normal, HelpTab::ShortcutsGuide, true
    });
    m_buttons.push_back({
        D2D1::RectF(18.0f, 52.0f, 182.0f, 78.0f),
        L"Shortcuts & Guide", ButtonAction::TabShortcuts, ButtonStyle::Tab, HelpTab::ShortcutsGuide, true
    });
    m_buttons.push_back({
        D2D1::RectF(190.0f, 52.0f, 392.0f, 78.0f),
        L"Donate & MIT License \u2665", ButtonAction::TabDonate, ButtonStyle::Tab, HelpTab::DonateLicense, true
    });
    m_buttons.push_back({
        D2D1::RectF(kWidthDip - 266.0f, kHeightDip - 46.0f, kWidthDip - 134.0f, kHeightDip - 16.0f),
        L"Open config.json", ButtonAction::OpenConfig, ButtonStyle::Normal, HelpTab::ShortcutsGuide, true
    });
    m_buttons.push_back({
        D2D1::RectF(kWidthDip - 122.0f, kHeightDip - 46.0f, kWidthDip - 18.0f, kHeightDip - 16.0f),
        L"Close (Esc)", ButtonAction::Close, ButtonStyle::Accent, HelpTab::ShortcutsGuide, true
    });

    // Donate & MIT License tab controls
    m_buttons.push_back({
        D2D1::RectF(32.0f, 212.0f, 188.0f, 242.0f),
        L"GitHub Repo", ButtonAction::OpenGitHub, ButtonStyle::Normal, HelpTab::DonateLicense, false
    });
    m_buttons.push_back({
        D2D1::RectF(198.0f, 212.0f, 386.0f, 242.0f),
        L"Website (hiuuu.github.io)", ButtonAction::OpenWebsite, ButtonStyle::Normal, HelpTab::DonateLicense, false
    });
    m_buttons.push_back({
        D2D1::RectF(kWidthDip - 154.0f, 352.0f, kWidthDip - 32.0f, 382.0f),
        m_copiedKind == 1 ? L"Copied \u2713" : L"Copy TRC-20",
        ButtonAction::CopyTrc20,
        m_copiedKind == 1 ? ButtonStyle::CopiedSuccess : ButtonStyle::Accent,
        HelpTab::DonateLicense, false
    });
    m_buttons.push_back({
        D2D1::RectF(kWidthDip - 154.0f, 424.0f, kWidthDip - 32.0f, 454.0f),
        m_copiedKind == 2 ? L"Copied \u2713" : L"Copy ERC-20",
        ButtonAction::CopyErc20,
        m_copiedKind == 2 ? ButtonStyle::CopiedSuccess : ButtonStyle::Accent,
        HelpTab::DonateLicense, false
    });
    m_buttons.push_back({
        D2D1::RectF(32.0f, 480.0f, 344.0f, 512.0f),
        L"Open Donate Page (hiuuu.github.io/#donate) \u2665",
        ButtonAction::OpenDonatePage, ButtonStyle::DonateAccent, HelpTab::DonateLicense, false
    });
}

bool HelpWindow::EnsureTextFormats() {
    if (!m_dwriteFactory) return false;
    if (m_titleFormat) return true;

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 15.5f, L"en-US", &m_titleFormat);

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-US", &m_sectionFormat);

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"en-US", &m_bodyFormat);
    if (m_bodyFormat) {
        m_bodyFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"fa-IR", &m_rtlFormat);
    if (m_rtlFormat) {
        m_rtlFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 10.5f, L"en-US", &m_badgeFormat);
    if (m_badgeFormat) {
        m_badgeFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_badgeFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"en-US", &m_monoFormat);
    if (m_monoFormat) {
        m_monoFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"en-US", &m_btnFormat);
    if (m_btnFormat) {
        m_btnFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_btnFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    return m_titleFormat && m_sectionFormat && m_bodyFormat &&
           m_rtlFormat && m_badgeFormat && m_monoFormat && m_btnFormat;
}

void HelpWindow::ReleaseResources() {
    if (m_rt) { m_rt->Release(); m_rt = nullptr; }
    if (m_titleFormat) { m_titleFormat->Release(); m_titleFormat = nullptr; }
    if (m_sectionFormat) { m_sectionFormat->Release(); m_sectionFormat = nullptr; }
    if (m_bodyFormat) { m_bodyFormat->Release(); m_bodyFormat = nullptr; }
    if (m_rtlFormat) { m_rtlFormat->Release(); m_rtlFormat = nullptr; }
    if (m_badgeFormat) { m_badgeFormat->Release(); m_badgeFormat = nullptr; }
    if (m_monoFormat) { m_monoFormat->Release(); m_monoFormat = nullptr; }
    if (m_btnFormat) { m_btnFormat->Release(); m_btnFormat = nullptr; }
    m_buttons.clear();
    m_copiedKind = 0;
    m_hoverIndex = -1;
    m_pressedIndex = -1;
    m_trackingLeave = false;
}

void HelpWindow::Show(const AppConfig& cfg, HelpTab initialTab) {
    m_cfg = cfg;
    m_activeTab = initialTab;
    m_copiedKind = 0;

    if (m_hwnd && IsWindow(m_hwnd)) {
        BuildButtons();
        ShowWindow(m_hwnd, SW_SHOWNORMAL);
        SetForegroundWindow(m_hwnd);
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }

    if (!m_hInstance || !m_d2dFactory || !EnsureTextFormats()) {
        return;
    }

    if (!m_classRegistered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = &HelpWindow::WndProc;
        wc.hInstance = m_hInstance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kHelpClassName;
        RegisterClassExW(&wc);
        m_classRegistered = true;
    }

    BuildButtons();

    POINT cursorPt{};
    GetCursorPos(&cursorPt);
    HMONITOR mon = MonitorFromPoint(cursorPt, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);

    UINT dpi = 96;
    if (HDC screenDc = GetDC(nullptr)) {
        dpi = static_cast<UINT>(GetDeviceCaps(screenDc, LOGPIXELSX));
        ReleaseDC(nullptr, screenDc);
    }

    m_dpi = dpi > 0 ? dpi : 96;
    const float scale = static_cast<float>(m_dpi) / 96.0f;
    const int widthPx = static_cast<int>(std::lround(kWidthDip * scale));
    const int heightPx = static_cast<int>(std::lround(kHeightDip * scale));

    const RECT wa = mi.rcWork;
    const int x = wa.left + std::max(0L, ((wa.right - wa.left) - widthPx) / 2);
    const int y = wa.top + std::max(0L, ((wa.bottom - wa.top) - heightPx) / 2);

    m_hwnd = CreateWindowExW(
        WS_EX_APPWINDOW,
        kHelpClassName,
        L"FarsiTypeGuard \u2014 Help, Shortcuts & Support",
        WS_POPUP | WS_SYSMENU,
        x, y, widthPx, heightPx,
        nullptr, nullptr, m_hInstance, this);
    if (!m_hwnd) {
        ReleaseResources();
        return;
    }

    const UINT winDpi = GetDpiForWindow(m_hwnd);
    if (winDpi > 0 && winDpi != m_dpi) {
        m_dpi = winDpi;
        const float newScale = static_cast<float>(m_dpi) / 96.0f;
        const int w2 = static_cast<int>(std::lround(kWidthDip * newScale));
        const int h2 = static_cast<int>(std::lround(kHeightDip * newScale));
        const int x2 = wa.left + std::max(0L, ((wa.right - wa.left) - w2) / 2);
        const int y2 = wa.top + std::max(0L, ((wa.bottom - wa.top) - h2) / 2);
        SetWindowPos(m_hwnd, nullptr, x2, y2, w2, h2, SWP_NOZORDER | SWP_NOACTIVATE);
    }

    const DWORD cornerPref = DWMWCP_ROUND;
    DwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

    ShowWindow(m_hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(m_hwnd);
    UpdateWindow(m_hwnd);
}

void HelpWindow::Close() {
    if (m_hwnd) {
        KillTimer(m_hwnd, kCopyResetTimerId);
        HWND hwnd = m_hwnd;
        m_hwnd = nullptr;
        DestroyWindow(hwnd);
    }
    ReleaseResources();
}

int HelpWindow::HitTestDip(float xDip, float yDip) const {
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const auto& btn = m_buttons[i];
        if (!btn.alwaysVisible && btn.visibleTab != m_activeTab) continue;
        const auto& r = btn.rectDip;
        if (xDip >= r.left && xDip <= r.right && yDip >= r.top && yDip <= r.bottom) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void HelpWindow::HandleMouseMove(POINT ptPx) {
    if (!m_trackingLeave) {
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = m_hwnd;
        TrackMouseEvent(&tme);
        m_trackingLeave = true;
    }

    const float scale = static_cast<float>(m_dpi) / 96.0f;
    const int hit = HitTestDip(static_cast<float>(ptPx.x) / scale, static_cast<float>(ptPx.y) / scale);
    if (hit != m_hoverIndex) {
        m_hoverIndex = hit;
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void HelpWindow::HandleMouseDown(POINT ptPx) {
    const float scale = static_cast<float>(m_dpi) / 96.0f;
    const float xDip = static_cast<float>(ptPx.x) / scale;
    const float yDip = static_cast<float>(ptPx.y) / scale;
    const int hit = HitTestDip(xDip, yDip);

    if (hit < 0 && yDip <= kHeaderHeightDip) {
        ReleaseCapture();
        SendMessageW(m_hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        return;
    }

    m_pressedIndex = hit;
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void HelpWindow::ExecuteButtonAction(ButtonAction action) {
    switch (action) {
        case ButtonAction::Close:
            Close();
            break;
        case ButtonAction::OpenConfig:
            if (m_onOpenConfig) m_onOpenConfig();
            break;
        case ButtonAction::TabShortcuts:
            m_activeTab = HelpTab::ShortcutsGuide;
            m_hoverIndex = -1;
            InvalidateRect(m_hwnd, nullptr, FALSE);
            break;
        case ButtonAction::TabDonate:
            m_activeTab = HelpTab::DonateLicense;
            m_hoverIndex = -1;
            InvalidateRect(m_hwnd, nullptr, FALSE);
            break;
        case ButtonAction::OpenGitHub:
            ShellExecuteW(nullptr, L"open", kGitHubRepoUrl, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case ButtonAction::OpenWebsite:
            ShellExecuteW(nullptr, L"open", kWebsiteUrl, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case ButtonAction::OpenDonatePage:
            ShellExecuteW(nullptr, L"open", kDonateUrl, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        case ButtonAction::CopyTrc20:
            if (CopyUnicodeToClipboard(m_hwnd, kTrc20Address)) {
                m_copiedKind = 1;
                BuildButtons();
                SetTimer(m_hwnd, kCopyResetTimerId, 1800, nullptr);
                InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            break;
        case ButtonAction::CopyErc20:
            if (CopyUnicodeToClipboard(m_hwnd, kErc20Address)) {
                m_copiedKind = 2;
                BuildButtons();
                SetTimer(m_hwnd, kCopyResetTimerId, 1800, nullptr);
                InvalidateRect(m_hwnd, nullptr, FALSE);
            }
            break;
    }
}

void HelpWindow::HandleMouseUp(POINT ptPx) {
    const float scale = static_cast<float>(m_dpi) / 96.0f;
    const int hit = HitTestDip(static_cast<float>(ptPx.x) / scale, static_cast<float>(ptPx.y) / scale);
    const int pressed = m_pressedIndex;
    m_pressedIndex = -1;
    InvalidateRect(m_hwnd, nullptr, FALSE);

    if (hit >= 0 && hit == pressed) {
        ExecuteButtonAction(m_buttons[static_cast<size_t>(hit)].action);
    }
}

LRESULT CALLBACK HelpWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<HelpWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<HelpWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE || wParam == VK_RETURN) {
                self->Close();
                return 0;
            }
            break;

        case WM_TIMER:
            if (wParam == kCopyResetTimerId) {
                KillTimer(hwnd, kCopyResetTimerId);
                self->m_copiedKind = 0;
                self->BuildButtons();
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            break;

        case WM_CLOSE:
            self->Close();
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, kCopyResetTimerId);
            self->m_hwnd = nullptr;
            self->ReleaseResources();
            return 0;

        case WM_DPICHANGED: {
            self->m_dpi = HIWORD(wParam);
            const auto* suggested = reinterpret_cast<const RECT*>(lParam);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                         suggested->right - suggested->left,
                         suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            if (self->m_rt) {
                self->m_rt->SetDpi(static_cast<float>(self->m_dpi), static_cast<float>(self->m_dpi));
                self->m_rt->Resize(D2D1::SizeU(
                    static_cast<UINT32>(suggested->right - suggested->left),
                    static_cast<UINT32>(suggested->bottom - suggested->top)));
            }
            return 0;
        }

        case WM_MOUSEMOVE:
            self->HandleMouseMove(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;

        case WM_MOUSELEAVE:
            self->m_trackingLeave = false;
            self->m_hoverIndex = -1;
            self->m_pressedIndex = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;

        case WM_LBUTTONDOWN:
            self->HandleMouseDown(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;

        case WM_LBUTTONUP:
            self->HandleMouseUp(POINT{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)});
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            BeginPaint(hwnd, &ps);
            self->Render();
            EndPaint(hwnd, &ps);
            return 0;
        }

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void HelpWindow::RenderShortcutsTab(
    ID2D1SolidColorBrush* borderBrush,
    ID2D1SolidColorBrush* cardBrush,
    ID2D1SolidColorBrush* cellBrush,
    ID2D1SolidColorBrush* keyPillBrush,
    ID2D1SolidColorBrush* dividerBrush,
    ID2D1SolidColorBrush* textPrimary,
    ID2D1SolidColorBrush* textMuted,
    ID2D1SolidColorBrush* textAccent) {

    // 1. Global Shortcuts (dynamically read from config.json)
    if (m_sectionFormat && textAccent) {
        const wchar_t* sec1 = L"1. Global Shortcuts (Active in config.json)";
        m_rt->DrawTextW(sec1, static_cast<UINT32>(wcslen(sec1)), m_sectionFormat,
                        D2D1::RectF(18.0f, 92.0f, kWidthDip - 18.0f, 112.0f), textAccent);
    }

    const D2D1_ROUNDED_RECT sec1Card = D2D1::RoundedRect(
        D2D1::RectF(18.0f, 114.0f, kWidthDip - 18.0f, 226.0f), 8.0f, 8.0f);
    if (cardBrush) m_rt->FillRoundedRectangle(sec1Card, cardBrush);
    if (borderBrush) m_rt->DrawRoundedRectangle(sec1Card, borderBrush, 0.9f);

    std::vector<std::wstring> paletteKeys;
    if (m_cfg.rightCtrlTapPalette) paletteKeys.push_back(L"Right Ctrl (Tap)");
    if (m_cfg.altCapsPalette) paletteKeys.push_back(L"Alt + Caps Lock");
    if (!m_cfg.paletteHotkey.empty()) paletteKeys.push_back(m_cfg.paletteHotkey);
    if (paletteKeys.empty()) paletteKeys.push_back(L"Tray Icon Double-Click");

    std::vector<std::wstring> convertKeys;
    if (m_cfg.ctrlCapsConvert) convertKeys.push_back(L"Ctrl + Caps Lock");
    if (!m_cfg.convertHotkey.empty()) convertKeys.push_back(m_cfg.convertHotkey);
    if (convertKeys.empty()) convertKeys.push_back(L"Palette Tab");

    struct ShortcutRow {
        std::wstring desc;
        std::wstring keys;
    };
    const std::array<ShortcutRow, 4> globalRows = {{
        {L"Switch Language (FA \u2194 EN)", m_cfg.capsLockSwitchEnabled ? L"Caps Lock" : L"Alt+Shift / Win+Space"},
        {L"Real Windows Caps Lock", m_cfg.capsLockSwitchEnabled ? L"Shift + Caps Lock" : L"Caps Lock"},
        {L"Open / Toggle Character Palette", JoinParts(paletteKeys)},
        {L"Convert Selected Text (FA \u2194 EN)", JoinParts(convertKeys)}
    }};

    for (size_t i = 0; i < globalRows.size(); ++i) {
        const float y = 119.0f + static_cast<float>(i) * 26.0f;
        if (i > 0 && dividerBrush) {
            m_rt->DrawLine(D2D1::Point2F(28.0f, y - 1.0f), D2D1::Point2F(kWidthDip - 28.0f, y - 1.0f), dividerBrush, 0.7f);
        }
        if (m_bodyFormat && textPrimary) {
            m_rt->DrawTextW(globalRows[i].desc.c_str(), static_cast<UINT32>(globalRows[i].desc.size()),
                            m_bodyFormat, D2D1::RectF(30.0f, y, 330.0f, y + 24.0f), textPrimary);
        }
        const D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(
            D2D1::RectF(340.0f, y + 2.0f, kWidthDip - 28.0f, y + 22.0f), 5.0f, 5.0f);
        if (keyPillBrush) m_rt->FillRoundedRectangle(pill, keyPillBrush);
        if (borderBrush) m_rt->DrawRoundedRectangle(pill, borderBrush, 0.7f);
        if (m_badgeFormat && textPrimary) {
            m_rt->DrawTextW(globalRows[i].keys.c_str(), static_cast<UINT32>(globalRows[i].keys.size()),
                            m_badgeFormat, D2D1::RectF(344.0f, y + 2.0f, kWidthDip - 32.0f, y + 22.0f), textPrimary);
        }
    }

    // 2. Palette Keyboard Mnemonics Cheat-Sheet
    if (m_sectionFormat && textAccent) {
        const wchar_t* sec2 = L"2. Character Palette Mnemonics (Zero-Mouse Instant Keys)";
        m_rt->DrawTextW(sec2, static_cast<UINT32>(wcslen(sec2)), m_sectionFormat,
                        D2D1::RectF(18.0f, 236.0f, kWidthDip - 18.0f, 256.0f), textAccent);
    }

    struct MnemonicItem {
        std::wstring key;
        std::wstring desc;
    };
    const std::array<MnemonicItem, 13> mnemonics = {{
        {L"Space", L"\u0646\u06CC\u0645\u200C\u0641\u0627\u0635\u0644\u0647 (ZWNJ)"},
        {L"K", L"\u06A9\u0634\u06CC\u062F\u0647 (\u0640)"},
        {L"M", L"RLM (U+200F)"},
        {L"[  /  ]", L"\u06AF\u06CC\u0648\u0645\u0647 (\u00AB / \u00BB)"},
        {L"W", L"\u067E\u0648\u0634\u0634 \u0647\u0648\u0634\u0645\u0646\u062F \u00AB...\u00BB"},
        {L"-", L"\u062E\u0637 \u062A\u06CC\u0631\u0647 \u0628\u0644\u0646\u062F (\u2014)"},
        {L".", L"\u0633\u0647\u200C\u0646\u0642\u0637\u0647 (\u2026)"},
        {L"A D S Q F X", L"\u0627\u0639\u0631\u0627\u0628 (\u25CC\u064E \u25CC\u0650 \u25CC\u064F \u25CC\u064B \u25CC\u0651 \u25CC\u0652)"},
        {L"N / G / R", L"\u0647\u0645\u0632\u0647 \u0648 \u0627\u0644\u0641 \u0645\u0642\u0635\u0648\u0631\u0647"},
        {L"1 / 2 / 3", L"\u0627\u0639\u062F\u0627\u062F \u0641\u0627\u0631\u0633\u06CC (\u066B \u066C \u066A)"},
        {L"Tab", L"\u062A\u0628\u062F\u06CC\u0644 \u0645\u062A\u0646 (FA \u2194 EN)"},
        {L"Arrows + Enter", L"\u0627\u0646\u062A\u062E\u0627\u0628 \u0648 \u062F\u0631\u062C"},
        {L"Esc", L"\u0628\u0633\u062A\u0646 \u067E\u0646\u0644"}
    }};

    constexpr size_t cols = 3;
    constexpr float gridX = 18.0f;
    constexpr float gridY = 260.0f;
    constexpr float colGap = 8.0f;
    constexpr float rowGap = 6.0f;
    constexpr float cellH = 30.0f;
    const float cellW = (kWidthDip - 2.0f * gridX - colGap * static_cast<float>(cols - 1)) / static_cast<float>(cols);

    for (size_t i = 0; i < mnemonics.size(); ++i) {
        const size_t col = i % cols;
        const size_t row = i / cols;
        const float cx = gridX + static_cast<float>(col) * (cellW + colGap);
        const float cy = gridY + static_cast<float>(row) * (cellH + rowGap);

        const D2D1_ROUNDED_RECT cellRr = D2D1::RoundedRect(
            D2D1::RectF(cx, cy, cx + cellW, cy + cellH), 6.0f, 6.0f);
        if (cellBrush) m_rt->FillRoundedRectangle(cellRr, cellBrush);
        if (borderBrush) m_rt->DrawRoundedRectangle(cellRr, borderBrush, 0.7f);

        const float keyW = (mnemonics[i].key.size() > 7) ? 88.0f : 64.0f;
        const D2D1_ROUNDED_RECT keyRr = D2D1::RoundedRect(
            D2D1::RectF(cx + 5.0f, cy + 5.0f, cx + 5.0f + keyW, cy + cellH - 5.0f), 4.0f, 4.0f);
        if (keyPillBrush) m_rt->FillRoundedRectangle(keyRr, keyPillBrush);

        if (m_badgeFormat && textAccent) {
            m_rt->DrawTextW(mnemonics[i].key.c_str(), static_cast<UINT32>(mnemonics[i].key.size()),
                            m_badgeFormat, D2D1::RectF(cx + 5.0f, cy + 4.0f, cx + 5.0f + keyW, cy + cellH - 4.0f), textAccent);
        }
        if (m_rtlFormat && textPrimary) {
            m_rt->DrawTextW(mnemonics[i].desc.c_str(), static_cast<UINT32>(mnemonics[i].desc.size()),
                            m_rtlFormat, D2D1::RectF(cx + 11.0f + keyW, cy + 2.0f, cx + cellW - 6.0f, cy + cellH - 2.0f), textPrimary);
        }
    }

    // 3. Smart Caret Pill & Head-Down Audio Guide
    if (m_sectionFormat && textAccent) {
        const wchar_t* sec3 = L"3. Smart Caret Pill & Head-Down Typing-Start Audio";
        m_rt->DrawTextW(sec3, static_cast<UINT32>(wcslen(sec3)), m_sectionFormat,
                        D2D1::RectF(18.0f, 444.0f, kWidthDip - 18.0f, 464.0f), textAccent);
    }

    const D2D1_ROUNDED_RECT sec3Card = D2D1::RoundedRect(
        D2D1::RectF(18.0f, 467.0f, kWidthDip - 18.0f, 534.0f), 8.0f, 8.0f);
    if (cardBrush) m_rt->FillRoundedRectangle(sec3Card, cardBrush);
    if (borderBrush) m_rt->DrawRoundedRectangle(sec3Card, borderBrush, 0.9f);

    if (m_bodyFormat && textPrimary && textMuted) {
        const wchar_t* pillLine = L"\u2022 Caret Pill (\u0641\u0627 / EN): Silently appears near your text cursor on window or language switch without stealing focus.";
        std::wostringstream audioLine;
        audioLine << L"\u2022 Typing-Start Audio: Chimes softly ONLY on your first printable keystroke after switching focus or a "
                  << (static_cast<double>(m_cfg.typingIdleThresholdMs) / 1000.0)
                  << L"s pause \u2014 never beeps on window/field clicks.";
        const std::wstring audioStr = audioLine.str();

        m_rt->DrawTextW(pillLine, static_cast<UINT32>(wcslen(pillLine)), m_bodyFormat,
                        D2D1::RectF(30.0f, 471.0f, kWidthDip - 30.0f, 499.0f), textPrimary);
        m_rt->DrawTextW(audioStr.c_str(), static_cast<UINT32>(audioStr.size()), m_bodyFormat,
                        D2D1::RectF(30.0f, 500.0f, kWidthDip - 30.0f, 530.0f), textMuted);
    }
}

void HelpWindow::RenderDonateTab(
    ID2D1SolidColorBrush* borderBrush,
    ID2D1SolidColorBrush* cardBrush,
    ID2D1SolidColorBrush* cellBrush,
    ID2D1SolidColorBrush* keyPillBrush,
    ID2D1SolidColorBrush* dividerBrush,
    ID2D1SolidColorBrush* textPrimary,
    ID2D1SolidColorBrush* textMuted,
    ID2D1SolidColorBrush* textAccent,
    ID2D1SolidColorBrush* donateRoseBrush) {

    // Card 1: MIT License Block
    if (m_sectionFormat && textAccent) {
        const wchar_t* licTitle = L"MIT License  \u2022  Free & Open-Source Software";
        m_rt->DrawTextW(licTitle, static_cast<UINT32>(wcslen(licTitle)), m_sectionFormat,
                        D2D1::RectF(18.0f, 94.0f, kWidthDip - 18.0f, 114.0f), textAccent);
    }

    const D2D1_ROUNDED_RECT licCard = D2D1::RoundedRect(
        D2D1::RectF(18.0f, 116.0f, kWidthDip - 18.0f, 254.0f), 8.0f, 8.0f);
    if (cardBrush) m_rt->FillRoundedRectangle(licCard, cardBrush);
    if (borderBrush) m_rt->DrawRoundedRectangle(licCard, borderBrush, 0.9f);

    if (m_sectionFormat && m_bodyFormat && textPrimary && textMuted) {
        const wchar_t* headline = L"FarsiTypeGuard \u2014 Free & Open-Source under the MIT License";
        const wchar_t* copyright = L"Copyright (c) 2026 Hamed Zandieh (The 25-Year+ Dev)";
        const wchar_t* summary = L"Free to use, copy, modify, merge, publish, and distribute with attribution, provided \"as is\" without warranty.";
        m_rt->DrawTextW(headline, static_cast<UINT32>(wcslen(headline)), m_sectionFormat,
                        D2D1::RectF(32.0f, 126.0f, kWidthDip - 32.0f, 148.0f), textPrimary);
        m_rt->DrawTextW(copyright, static_cast<UINT32>(wcslen(copyright)), m_bodyFormat,
                        D2D1::RectF(32.0f, 150.0f, kWidthDip - 32.0f, 172.0f), textAccent);
        m_rt->DrawTextW(summary, static_cast<UINT32>(wcslen(summary)), m_bodyFormat,
                        D2D1::RectF(32.0f, 174.0f, kWidthDip - 32.0f, 204.0f), textMuted);
    }

    // Card 2: Crypto Donation Block
    if (m_sectionFormat && donateRoseBrush) {
        const wchar_t* donTitle = L"Support Development  \u2665  Crypto Donations";
        m_rt->DrawTextW(donTitle, static_cast<UINT32>(wcslen(donTitle)), m_sectionFormat,
                        D2D1::RectF(18.0f, 268.0f, kWidthDip - 18.0f, 288.0f), donateRoseBrush);
    }

    const D2D1_ROUNDED_RECT donCard = D2D1::RoundedRect(
        D2D1::RectF(18.0f, 290.0f, kWidthDip - 18.0f, 528.0f), 8.0f, 8.0f);
    if (cardBrush) m_rt->FillRoundedRectangle(donCard, cardBrush);
    if (borderBrush) m_rt->DrawRoundedRectangle(donCard, borderBrush, 0.9f);

    if (m_bodyFormat && textMuted) {
        const wchar_t* note = L"All tools by The 25-Year+ Dev are 100% free. Support is optional and appreciated.";
        m_rt->DrawTextW(note, static_cast<UINT32>(wcslen(note)), m_bodyFormat,
                        D2D1::RectF(32.0f, 298.0f, kWidthDip - 32.0f, 322.0f), textMuted);
    }
    if (dividerBrush) {
        m_rt->DrawLine(D2D1::Point2F(32.0f, 325.0f), D2D1::Point2F(kWidthDip - 32.0f, 325.0f), dividerBrush, 0.8f);
    }

    // TRC-20 row
    if (m_sectionFormat && textPrimary) {
        const wchar_t* trcLabel = L"TRON / USDT (TRC-20)";
        m_rt->DrawTextW(trcLabel, static_cast<UINT32>(wcslen(trcLabel)), m_sectionFormat,
                        D2D1::RectF(32.0f, 331.0f, 320.0f, 350.0f), textPrimary);
    }
    const D2D1_ROUNDED_RECT trcBox = D2D1::RoundedRect(
        D2D1::RectF(32.0f, 352.0f, kWidthDip - 166.0f, 382.0f), 6.0f, 6.0f);
    if (keyPillBrush) m_rt->FillRoundedRectangle(trcBox, keyPillBrush);
    if (borderBrush) m_rt->DrawRoundedRectangle(trcBox, borderBrush, 0.8f);
    if (m_monoFormat && textPrimary) {
        m_rt->DrawTextW(kTrc20Address, static_cast<UINT32>(wcslen(kTrc20Address)), m_monoFormat,
                        D2D1::RectF(42.0f, 352.0f, kWidthDip - 174.0f, 382.0f), textPrimary);
    }

    // ERC-20 row
    if (m_sectionFormat && textPrimary) {
        const wchar_t* ercLabel = L"ETH / USDT (ERC-20)";
        m_rt->DrawTextW(ercLabel, static_cast<UINT32>(wcslen(ercLabel)), m_sectionFormat,
                        D2D1::RectF(32.0f, 403.0f, 320.0f, 422.0f), textPrimary);
    }
    const D2D1_ROUNDED_RECT ercBox = D2D1::RoundedRect(
        D2D1::RectF(32.0f, 424.0f, kWidthDip - 166.0f, 454.0f), 6.0f, 6.0f);
    if (cellBrush) m_rt->FillRoundedRectangle(ercBox, cellBrush);
    if (borderBrush) m_rt->DrawRoundedRectangle(ercBox, borderBrush, 0.8f);
    if (m_monoFormat && textPrimary) {
        m_rt->DrawTextW(kErc20Address, static_cast<UINT32>(wcslen(kErc20Address)), m_monoFormat,
                        D2D1::RectF(42.0f, 424.0f, kWidthDip - 174.0f, 454.0f), textPrimary);
    }

    if (m_rtlFormat && textMuted) {
        const wchar_t* faNote = L"\u062A\u0645\u0627\u0645 \u0627\u0628\u0632\u0627\u0631\u0647\u0627\u06CC The 25-Year+ Dev \u06F1\u06F0\u06F0\u066A \u0631\u0627\u06CC\u06AF\u0627\u0646 \u0648 \u0645\u062A\u0646\u200C\u0628\u0627\u0632 \u0647\u0633\u062A\u0646\u062F.";
        m_rt->DrawTextW(faNote, static_cast<UINT32>(wcslen(faNote)), m_rtlFormat,
                        D2D1::RectF(356.0f, 480.0f, kWidthDip - 32.0f, 512.0f), textMuted);
    }
}

void HelpWindow::Render() {
    if (!m_hwnd || !m_d2dFactory) return;

    if (!m_rt) {
        RECT rc{};
        GetClientRect(m_hwnd, &rc);
        const D2D1_SIZE_U sz = D2D1::SizeU(
            static_cast<UINT32>(std::max(1L, rc.right - rc.left)),
            static_cast<UINT32>(std::max(1L, rc.bottom - rc.top)));
        const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            static_cast<float>(m_dpi), static_cast<float>(m_dpi));
        if (FAILED(m_d2dFactory->CreateHwndRenderTarget(
                props, D2D1::HwndRenderTargetProperties(m_hwnd, sz), &m_rt))) {
            return;
        }
    }

    m_rt->BeginDraw();
    m_rt->Clear(D2D1::ColorF(0x0F172A, 1.0f));

    ID2D1SolidColorBrush* borderBrush = nullptr;
    ID2D1SolidColorBrush* cardBrush = nullptr;
    ID2D1SolidColorBrush* cellBrush = nullptr;
    ID2D1SolidColorBrush* hoverBrush = nullptr;
    ID2D1SolidColorBrush* pressBrush = nullptr;
    ID2D1SolidColorBrush* accentBrush = nullptr;
    ID2D1SolidColorBrush* accentHoverBrush = nullptr;
    ID2D1SolidColorBrush* tabActiveBrush = nullptr;
    ID2D1SolidColorBrush* donateBtnBrush = nullptr;
    ID2D1SolidColorBrush* donateHoverBrush = nullptr;
    ID2D1SolidColorBrush* copiedBrush = nullptr;
    ID2D1SolidColorBrush* keyPillBrush = nullptr;
    ID2D1SolidColorBrush* dividerBrush = nullptr;
    ID2D1SolidColorBrush* textPrimary = nullptr;
    ID2D1SolidColorBrush* textMuted = nullptr;
    ID2D1SolidColorBrush* textAccent = nullptr;
    ID2D1SolidColorBrush* donateRoseBrush = nullptr;

    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x2B3548, 1.0f), &borderBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x162032, 1.0f), &cardBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x1E293B, 1.0f), &cellBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x334155, 1.0f), &hoverBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x475569, 1.0f), &pressBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x0F766E, 1.0f), &accentBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x14B8A6, 1.0f), &accentHoverBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x0F2942, 1.0f), &tabActiveBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x9D174D, 1.0f), &donateBtnBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0xBE185D, 1.0f), &donateHoverBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x059669, 1.0f), &copiedBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x0F2942, 1.0f), &keyPillBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x1E293B, 1.0f), &dividerBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0xF8FAFC, 1.0f), &textPrimary);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x94A3B8, 1.0f), &textMuted);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x38BDF8, 1.0f), &textAccent);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0xFB7185, 1.0f), &donateRoseBrush);

    if (borderBrush) {
        m_rt->DrawRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, kWidthDip - 0.5f, kHeightDip - 0.5f), 10.0f, 10.0f),
            borderBrush, 1.2f);
    }

    // Header
    if (m_titleFormat && textPrimary) {
        const wchar_t* title = L"FarsiTypeGuard \u2014 Help, Shortcuts & Support";
        m_rt->DrawTextW(title, static_cast<UINT32>(wcslen(title)), m_titleFormat,
                        D2D1::RectF(18.0f, 12.0f, 430.0f, 35.0f), textPrimary);
    }
    if (m_rtlFormat && textMuted) {
        const wchar_t* rtlTitle = L"\u0631\u0627\u0647\u0646\u0645\u0627\u060C \u0645\u06CC\u0627\u0646\u0628\u0631\u0647\u0627 \u0648 \u062D\u0645\u0627\u06CC\u062A";
        m_rt->DrawTextW(rtlTitle, static_cast<UINT32>(wcslen(rtlTitle)), m_rtlFormat,
                        D2D1::RectF(435.0f, 12.0f, kWidthDip - 50.0f, 35.0f), textMuted);
    }
    if (dividerBrush) {
        m_rt->DrawLine(D2D1::Point2F(18.0f, 45.0f), D2D1::Point2F(kWidthDip - 18.0f, 45.0f), dividerBrush, 1.0f);
        m_rt->DrawLine(D2D1::Point2F(18.0f, 83.0f), D2D1::Point2F(kWidthDip - 18.0f, 83.0f), dividerBrush, 1.0f);
    }

    // Active tab body
    if (m_activeTab == HelpTab::ShortcutsGuide) {
        RenderShortcutsTab(borderBrush, cardBrush, cellBrush, keyPillBrush, dividerBrush,
                           textPrimary, textMuted, textAccent);
    } else {
        RenderDonateTab(borderBrush, cardBrush, cellBrush, keyPillBrush, dividerBrush,
                        textPrimary, textMuted, textAccent, donateRoseBrush);
    }

    // Footer tip
    if (m_bodyFormat && textMuted) {
        const wchar_t* tip = L"All shortcuts & audio settings are customizable in config.json (auto-reloaded on save).";
        m_rt->DrawTextW(tip, static_cast<UINT32>(wcslen(tip)), m_bodyFormat,
                        D2D1::RectF(18.0f, kHeightDip - 46.0f, kWidthDip - 278.0f, kHeightDip - 16.0f), textMuted);
    }

    // Render all visible buttons
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const auto& btn = m_buttons[i];
        if (!btn.alwaysVisible && btn.visibleTab != m_activeTab) continue;

        const bool isHovered = (static_cast<int>(i) == m_hoverIndex);
        const bool isPressed = (static_cast<int>(i) == m_pressedIndex);
        const bool isActiveTabBtn =
            (btn.action == ButtonAction::TabShortcuts && m_activeTab == HelpTab::ShortcutsGuide) ||
            (btn.action == ButtonAction::TabDonate && m_activeTab == HelpTab::DonateLicense);

        ID2D1SolidColorBrush* bg = cellBrush;
        if (btn.style == ButtonStyle::CopiedSuccess) {
            bg = copiedBrush;
        } else if (btn.style == ButtonStyle::DonateAccent) {
            bg = isPressed ? pressBrush : (isHovered ? donateHoverBrush : donateBtnBrush);
        } else if (btn.style == ButtonStyle::Accent) {
            bg = isPressed ? pressBrush : (isHovered ? accentHoverBrush : accentBrush);
        } else if (btn.style == ButtonStyle::Tab) {
            bg = isActiveTabBtn ? tabActiveBrush : (isHovered ? hoverBrush : cardBrush);
        } else if (isPressed) {
            bg = pressBrush;
        } else if (isHovered) {
            bg = hoverBrush;
        }

        const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(btn.rectDip, 6.0f, 6.0f);
        if (bg) m_rt->FillRoundedRectangle(rr, bg);

        if (btn.style == ButtonStyle::Tab && isActiveTabBtn && textAccent) {
            m_rt->DrawRoundedRectangle(rr, textAccent, 1.1f);
        } else if (btn.style != ButtonStyle::Accent && btn.style != ButtonStyle::DonateAccent &&
                   btn.style != ButtonStyle::CopiedSuccess && borderBrush) {
            m_rt->DrawRoundedRectangle(rr, borderBrush, 0.9f);
        }

        ID2D1SolidColorBrush* fg = (btn.style == ButtonStyle::Tab && !isActiveTabBtn && !isHovered)
            ? textMuted
            : textPrimary;
        if (m_btnFormat && fg) {
            m_rt->DrawTextW(btn.label.c_str(), static_cast<UINT32>(btn.label.size()),
                            m_btnFormat, btn.rectDip, fg);
        }
    }

    auto safeRelease = [](auto*& p) {
        if (p) { p->Release(); p = nullptr; }
    };
    safeRelease(borderBrush);
    safeRelease(cardBrush);
    safeRelease(cellBrush);
    safeRelease(hoverBrush);
    safeRelease(pressBrush);
    safeRelease(accentBrush);
    safeRelease(accentHoverBrush);
    safeRelease(tabActiveBrush);
    safeRelease(donateBtnBrush);
    safeRelease(donateHoverBrush);
    safeRelease(copiedBrush);
    safeRelease(keyPillBrush);
    safeRelease(dividerBrush);
    safeRelease(textPrimary);
    safeRelease(textMuted);
    safeRelease(textAccent);
    safeRelease(donateRoseBrush);

    if (m_rt->EndDraw() == D2DERR_RECREATE_TARGET) {
        m_rt->Release();
        m_rt = nullptr;
    }
}

} // namespace ftg::ui
