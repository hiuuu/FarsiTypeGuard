#include "ui/CharacterPaletteWindow.h"
#include "overlay/CaretResolver.h"
#include <dwmapi.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <limits>

#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif

namespace ftg::ui {

namespace {
constexpr wchar_t kPaletteClassName[] = L"FarsiTypeGuard_CharPalette";

float RectCenterX(const D2D1_RECT_F& r) noexcept { return (r.left + r.right) * 0.5f; }
} // namespace

CharacterPaletteWindow::~CharacterPaletteWindow() {
    Destroy();
}

bool CharacterPaletteWindow::Create(
    HINSTANCE hInstance,
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    ActionCallback onAction,
    BoundsChangedCallback onBoundsChanged) {
    m_d2dFactory = d2dFactory;
    m_dwriteFactory = dwriteFactory;
    m_onAction = std::move(onAction);
    m_onBoundsChanged = std::move(onBoundsChanged);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &CharacterPaletteWindow::WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kPaletteClassName;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kPaletteClassName,
        L"FarsiTypeGuard Palette",
        WS_POPUP,
        0, 0, static_cast<int>(kWidthDip), static_cast<int>(kHeightDip),
        nullptr, nullptr, hInstance, this);
    if (!m_hwnd) return false;

    const DWORD cornerPref = DWMWCP_ROUND;
    DwmSetWindowAttribute(m_hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-US", &m_titleFormat);

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_MEDIUM, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 15.5f, L"fa-IR", &m_btnFormat);
    if (m_btnFormat) {
        m_btnFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_btnFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"fa-IR", &m_smallFormat);
    if (m_smallFormat) {
        m_smallFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_smallFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 8.2f, L"en-US", &m_badgeFormat);
    if (m_badgeFormat) {
        m_badgeFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        m_badgeFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 11.5f, L"fa-IR", &m_footerFormat);
    if (m_footerFormat) {
        m_footerFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL, 10.2f, L"fa-IR", &m_hintBarFormat);
    if (m_hintBarFormat) {
        m_hintBarFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_hintBarFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    }

    BuildLayout();
    return true;
}

void CharacterPaletteWindow::Destroy() {
    if (m_rt) {
        m_rt->Release();
        m_rt = nullptr;
    }
    if (m_titleFormat) { m_titleFormat->Release(); m_titleFormat = nullptr; }
    if (m_btnFormat) { m_btnFormat->Release(); m_btnFormat = nullptr; }
    if (m_smallFormat) { m_smallFormat->Release(); m_smallFormat = nullptr; }
    if (m_badgeFormat) { m_badgeFormat->Release(); m_badgeFormat = nullptr; }
    if (m_footerFormat) { m_footerFormat->Release(); m_footerFormat = nullptr; }
    if (m_hintBarFormat) { m_hintBarFormat->Release(); m_hintBarFormat = nullptr; }
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
}

void CharacterPaletteWindow::BuildLayout() {
    m_buttons.clear();
    int nextId = 1;

    // Header controls (row = 0): Donate (♥) + Help (?) + Pin + Close
    m_buttons.push_back({
        nextId++, 0, D2D1::RectF(kWidthDip - 122.0f, 8.0f, kWidthDip - 98.0f, 30.0f),
        L"\u2665", L"", L"\u062D\u0645\u0627\u06CC\u062A \u0627\u0632 \u062A\u0648\u0633\u0639\u0647 / Support & Donate", L"\u2665",
        L"", 0, PaletteActionType::OpenDonate, false, true
    });
    m_buttons.push_back({
        nextId++, 0, D2D1::RectF(kWidthDip - 94.0f, 8.0f, kWidthDip - 70.0f, 30.0f),
        L"?", L"", L"\u0631\u0627\u0647\u0646\u0645\u0627 \u0648 \u0645\u06CC\u0627\u0646\u0628\u0631\u0647\u0627 (F1)", L"F1",
        L"", VK_F1, PaletteActionType::OpenHelp, false, true
    });
    m_buttons.push_back({
        nextId++, 0, D2D1::RectF(kWidthDip - 66.0f, 8.0f, kWidthDip - 38.0f, 30.0f),
        L"Pin", L"", L"\u067E\u06CC\u0646 \u06A9\u0631\u062F\u0646 \u067E\u0646\u062C\u0631\u0647", L"Pin",
        L"", 0, PaletteActionType::TogglePin, false, true
    });
    m_buttons.push_back({
        nextId++, 0, D2D1::RectF(kWidthDip - 34.0f, 8.0f, kWidthDip - 10.0f, 30.0f),
        L"\u2715", L"", L"\u0628\u0633\u062A\u0646 (Esc)", L"Esc",
        L"", VK_ESCAPE, PaletteActionType::Close, false, true
    });

    constexpr float marginX = 12.0f;
    constexpr float gap = 6.0f;
    constexpr float rowH = 44.0f;

    struct ItemDef {
        std::wstring label;
        std::wstring insert;
        std::wstring tip;
        std::wstring code;
        std::wstring shortcutHint;
        UINT shortcutVk = 0;
        PaletteActionType action = PaletteActionType::InsertText;
    };

    // Row 1: Spacing & Structure (8 buttons)
    const std::vector<ItemDef> row1 = {
        {L"\u0646\u200C\u0641", L"\u200C", L"\u0646\u06CC\u0645\u200C\u0641\u0627\u0635\u0644\u0647 (ZWNJ)", L"U+200C", L"Spc", VK_SPACE},
        {L"\u0640", L"\u0640", L"\u062E\u0637 \u062A\u06CC\u0631\u0647 \u067E\u06CC\u0648\u0633\u062A\u0647 / \u06A9\u0634\u06CC\u062F\u0647", L"U+0640", L"K", 'K'},
        {L"RLM \u200F", L"\u200F", L"\u0646\u0634\u0627\u0646\u06AF\u0631 \u0631\u0627\u0633\u062A\u200C\u0628\u0647\u200C\u0686\u067E (RLM)", L"U+200F", L"M", 'M'},
        {L"\u00AB", L"\u00AB", L"\u06AF\u06CC\u0648\u0645\u0647 \u0628\u0627\u0632", L"U+00AB", L"[", VK_OEM_4},
        {L"\u00BB", L"\u00BB", L"\u06AF\u06CC\u0648\u0645\u0647 \u0628\u0633\u062A\u0647", L"U+00BB", L"]", VK_OEM_6},
        {L"\u00AB...\u00BB", L"", L"\u06AF\u06CC\u0648\u0645\u0647\u200C\u06AF\u0630\u0627\u0631\u06CC \u0647\u0648\u0634\u0645\u0646\u062F \u0645\u062A\u0646", L"Smart", L"W", 'W', PaletteActionType::SmartWrapGuillemets},
        {L"\u2014", L"\u2014", L"\u062E\u0637 \u062A\u06CC\u0631\u0647 \u0628\u0644\u0646\u062F (Em Dash)", L"U+2014", L"-", VK_OEM_MINUS},
        {L"\u2026", L"\u2026", L"\u0633\u0647 \u0646\u0642\u0637\u0647 \u06CC\u06A9\u067E\u0627\u0631\u0686\u0647 (Ellipsis)", L"U+2026", L".", VK_OEM_PERIOD}
    };

    const float row1Y = 44.0f;
    const float row1BtnW = (kWidthDip - 2.0f * marginX - gap * (row1.size() - 1)) / static_cast<float>(row1.size());
    for (size_t i = 0; i < row1.size(); ++i) {
        const float x = marginX + static_cast<float>(i) * (row1BtnW + gap);
        m_buttons.push_back({
            nextId++, 1, D2D1::RectF(x, row1Y, x + row1BtnW, row1Y + rowH),
            row1[i].label, row1[i].insert, row1[i].tip, row1[i].code,
            row1[i].shortcutHint, row1[i].shortcutVk, row1[i].action, false, false
        });
    }

    // Row 2: Diacritics & Hamza (9 buttons, dotted circle U+25CC)
    const std::vector<ItemDef> row2 = {
        {L"\u25CC\u064E", L"\u064E", L"\u0641\u062A\u062D\u0647 (\u0632\u0628\u0631)", L"U+064E", L"A", 'A'},
        {L"\u25CC\u0650", L"\u0650", L"\u06A9\u0633\u0631\u0647 (\u0632\u06CC\u0631)", L"U+0650", L"D", 'D'},
        {L"\u25CC\u064F", L"\u064F", L"\u0636\u0645\u0647 (\u067E\u06CC\u0634)", L"U+064F", L"S", 'S'},
        {L"\u25CC\u064B", L"\u064B", L"\u062A\u0646\u0648\u06CC\u0646 \u0646\u0635\u0628", L"U+064B", L"Q", 'Q'},
        {L"\u25CC\u0651", L"\u0651", L"\u062A\u0634\u062F\u06CC\u062F", L"U+0651", L"F", 'F'},
        {L"\u25CC\u0652", L"\u0652", L"\u0633\u0627\u06A9\u0646 (\u0633\u06A9\u0648\u0646)", L"U+0652", L"X", 'X'},
        {L"\u25CC\u0654", L"\u0654", L"\u0647\u0645\u0632\u0647 \u06A9\u0648\u0686\u06A9 \u0628\u0627\u0644\u0627 (\u0647\u0654)", L"U+0654", L"N", 'N'},
        {L"\u06C0", L"\u06C0", L"\u0647\u0640 \u0628\u0627 \u0647\u0645\u0632\u0647 \u0633\u0631\u0647\u0645 (\u06C0)", L"U+06C0", L"G", 'G'},
        {L"\u25CC\u0670", L"\u0670", L"\u0627\u0644\u0641 \u0645\u0642\u0635\u0648\u0631\u0647 / \u06A9\u0648\u062A\u0627\u0647", L"U+0670", L"R", 'R'}
    };

    const float row2Y = row1Y + rowH + 8.0f;
    const float row2BtnW = (kWidthDip - 2.0f * marginX - gap * (row2.size() - 1)) / static_cast<float>(row2.size());
    for (size_t i = 0; i < row2.size(); ++i) {
        const float x = marginX + static_cast<float>(i) * (row2BtnW + gap);
        m_buttons.push_back({
            nextId++, 2, D2D1::RectF(x, row2Y, x + row2BtnW, row2Y + rowH),
            row2[i].label, row2[i].insert, row2[i].tip, row2[i].code,
            row2[i].shortcutHint, row2[i].shortcutVk, row2[i].action, false, false
        });
    }

    // Row 3: Numbers (3 buttons) + Prominent Convert Layout Action (FA <-> EN)
    const float row3Y = row2Y + rowH + 8.0f;
    const float numBtnW = 50.0f;
    const std::vector<ItemDef> row3Nums = {
        {L"\u066B", L"\u066B", L"\u0645\u0645\u06CC\u0632 \u0627\u0639\u0634\u0627\u0631 \u0641\u0627\u0631\u0633\u06CC", L"U+066B", L"1", '1'},
        {L"\u066C", L"\u066C", L"\u062C\u062F\u0627\u06A9\u0646\u0646\u062F\u0647 \u0647\u0632\u0627\u0631\u06AF\u0627\u0646", L"U+066C", L"2", '2'},
        {L"\u066A", L"\u066A", L"\u062F\u0631\u0635\u062F \u0641\u0627\u0631\u0633\u06CC", L"U+066A", L"3", '3'}
    };
    float curX = marginX;
    for (const auto& item : row3Nums) {
        m_buttons.push_back({
            nextId++, 3, D2D1::RectF(curX, row3Y, curX + numBtnW, row3Y + rowH),
            item.label, item.insert, item.tip, item.code,
            item.shortcutHint, item.shortcutVk, item.action, false, false
        });
        curX += numBtnW + gap;
    }

    m_buttons.push_back({
        nextId++, 3, D2D1::RectF(curX, row3Y, kWidthDip - marginX, row3Y + rowH),
        L"FA \u2194 EN   \u062A\u0628\u062F\u06CC\u0644 \u0645\u062A\u0646 \u0627\u0646\u062A\u062E\u0627\u0628\u200C\u0634\u062F\u0647",
        L"",
        L"\u062A\u0628\u062F\u06CC\u0644 \u062E\u0648\u062F\u06A9\u0627\u0631 \u0686\u06CC\u062F\u0645\u0627\u0646 \u0645\u062A\u0646 \u0627\u0646\u062A\u062E\u0627\u0628\u200C\u0634\u062F\u0647 (FA \u2194 EN)",
        L"Tab",
        L"Tab", VK_TAB, PaletteActionType::ConvertSelection, true, false
    });
}

void CharacterPaletteWindow::ShowNearCaret(const DetectedLanguage& lang, const CaretPosition& caret, const AppConfig& cfg) {
    if (!m_hwnd) return;
    m_lang = lang;

    const std::wstring langKey = cfg.capsLockSwitchEnabled ? L"Caps" : L"Alt+Shift";
    const std::wstring convKey = cfg.ctrlCapsConvert
        ? L"Ctrl+Caps"
        : (cfg.convertHotkey.empty() ? L"Tab" : cfg.convertHotkey);
    m_shortcutHintBar =
        langKey + L": \u0632\u0628\u0627\u0646   \u2022   " +
        convKey + L": \u062A\u0628\u062F\u06CC\u0644   \u2022   " +
        L"F1: \u0631\u0627\u0647\u0646\u0645\u0627   \u2022   " +
        L"Esc: \u0628\u0633\u062A\u0646";

    m_dpi = caret.dpi > 0 ? caret.dpi : 96;
    const float scale = static_cast<float>(m_dpi) / 96.0f;
    const int widthPx = static_cast<int>(std::lround(kWidthDip * scale));
    const int heightPx = static_cast<int>(std::lround(kHeightDip * scale));

    const POINT pt = ftg::overlay::CaretResolver::ComputeClampedPopupOrigin(caret, widthPx, heightPx, static_cast<int>(8 * scale));
    m_hoverIndex = -1;
    m_pressedIndex = -1;
    m_dragging = false;

    // Default keyboard selection to first interactive button (ZWNJ)
    m_selectedIndex = -1;
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        if (m_buttons[i].row > 0) {
            m_selectedIndex = static_cast<int>(i);
            break;
        }
    }

    // Strictly non-activating show (never SetForegroundWindow / SetFocus)
    SetWindowPos(m_hwnd, HWND_TOPMOST, pt.x, pt.y, widthPx, heightPx, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    if (m_rt) {
        m_rt->SetDpi(static_cast<float>(m_dpi), static_cast<float>(m_dpi));
        m_rt->Resize(D2D1::SizeU(static_cast<UINT32>(widthPx), static_cast<UINT32>(heightPx)));
    }
    InvalidateRect(m_hwnd, nullptr, FALSE);
    UpdateWindow(m_hwnd);
}

void CharacterPaletteWindow::UpdateLanguage(const DetectedLanguage& lang) {
    m_lang = lang;
    if (IsVisible()) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void CharacterPaletteWindow::Hide() {
    if (m_dragging) {
        ReleaseCapture();
        m_dragging = false;
    }
    if (m_hwnd) {
        ShowWindow(m_hwnd, SW_HIDE);
    }
}

bool CharacterPaletteWindow::IsVisible() const noexcept {
    return m_hwnd && IsWindowVisible(m_hwnd);
}

void CharacterPaletteWindow::SetPinned(bool pinned) {
    m_pinned = pinned;
    if (IsVisible()) {
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

RECT CharacterPaletteWindow::GetWindowRectScreen() const noexcept {
    RECT rc{};
    if (m_hwnd) GetWindowRect(m_hwnd, &rc);
    return rc;
}

int CharacterPaletteWindow::HitTestDip(float xDip, float yDip) const {
    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const auto& r = m_buttons[i].rectDip;
        if (xDip >= r.left && xDip <= r.right && yDip >= r.top && yDip <= r.bottom) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void CharacterPaletteWindow::MoveSelectionByArrow(UINT arrowVk) {
    if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_buttons.size()) ||
        m_buttons[static_cast<size_t>(m_selectedIndex)].row == 0) {
        for (size_t i = 0; i < m_buttons.size(); ++i) {
            if (m_buttons[i].row > 0) {
                m_selectedIndex = static_cast<int>(i);
                InvalidateRect(m_hwnd, nullptr, FALSE);
                return;
            }
        }
        return;
    }

    const auto& cur = m_buttons[static_cast<size_t>(m_selectedIndex)];
    const float curCx = RectCenterX(cur.rectDip);

    if (arrowVk == VK_LEFT || arrowVk == VK_RIGHT) {
        int best = -1;
        float bestDist = (std::numeric_limits<float>::max)();
        for (size_t i = 0; i < m_buttons.size(); ++i) {
            if (m_buttons[i].row != cur.row || static_cast<int>(i) == m_selectedIndex) continue;
            const float dx = RectCenterX(m_buttons[i].rectDip) - curCx;
            if ((arrowVk == VK_RIGHT && dx > 0.0f) || (arrowVk == VK_LEFT && dx < 0.0f)) {
                if (std::abs(dx) < bestDist) {
                    bestDist = std::abs(dx);
                    best = static_cast<int>(i);
                }
            }
        }
        if (best < 0) {
            // Wrap within current row
            for (size_t i = 0; i < m_buttons.size(); ++i) {
                if (m_buttons[i].row != cur.row) continue;
                if (arrowVk == VK_RIGHT) {
                    best = static_cast<int>(i);
                    break;
                } else {
                    best = static_cast<int>(i);
                }
            }
        }
        if (best >= 0) m_selectedIndex = best;
    } else if (arrowVk == VK_UP || arrowVk == VK_DOWN) {
        int targetRow = cur.row + (arrowVk == VK_DOWN ? 1 : -1);
        if (targetRow < 1) targetRow = 3;
        if (targetRow > 3) targetRow = 1;

        int best = -1;
        float bestDist = (std::numeric_limits<float>::max)();
        for (size_t i = 0; i < m_buttons.size(); ++i) {
            if (m_buttons[i].row != targetRow) continue;
            const float dist = std::abs(RectCenterX(m_buttons[i].rectDip) - curCx);
            if (dist < bestDist) {
                bestDist = dist;
                best = static_cast<int>(i);
            }
        }
        if (best >= 0) m_selectedIndex = best;
    }

    InvalidateRect(m_hwnd, nullptr, FALSE);
}

bool CharacterPaletteWindow::HandleKey(UINT vkCode) {
    if (!IsVisible()) return false;

    if (vkCode == VK_ESCAPE) {
        for (const auto& btn : m_buttons) {
            if (btn.action == PaletteActionType::Close && m_onAction) {
                m_onAction(btn);
                return true;
            }
        }
        return false;
    }

    if (vkCode == VK_F1) {
        for (const auto& btn : m_buttons) {
            if (btn.action == PaletteActionType::OpenHelp && m_onAction) {
                m_onAction(btn);
                return true;
            }
        }
        return false;
    }

    if (vkCode == VK_LEFT || vkCode == VK_RIGHT || vkCode == VK_UP || vkCode == VK_DOWN) {
        MoveSelectionByArrow(vkCode);
        return true;
    }

    if (vkCode == VK_RETURN) {
        if (m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(m_buttons.size()) && m_onAction) {
            m_onAction(m_buttons[static_cast<size_t>(m_selectedIndex)]);
            return true;
        }
        return false;
    }

    for (size_t i = 0; i < m_buttons.size(); ++i) {
        if (m_buttons[i].row > 0 && m_buttons[i].shortcutVk == vkCode) {
            m_selectedIndex = static_cast<int>(i);
            InvalidateRect(m_hwnd, nullptr, FALSE);
            if (m_onAction) {
                m_onAction(m_buttons[i]);
            }
            return true;
        }
    }
    return false;
}

void CharacterPaletteWindow::HandleMouseMove(POINT ptPx) {
    if (m_dragging) {
        POINT curScreen{};
        GetCursorPos(&curScreen);
        const int newX = m_dragWindowOrigin.x + (curScreen.x - m_dragStartScreen.x);
        const int newY = m_dragWindowOrigin.y + (curScreen.y - m_dragStartScreen.y);
        // Manual non-activating repositioning (never HTCAPTION / SC_MOVE)
        SetWindowPos(m_hwnd, HWND_TOPMOST, newX, newY, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
        if (m_onBoundsChanged) {
            m_onBoundsChanged(GetWindowRectScreen());
        }
        return;
    }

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

void CharacterPaletteWindow::HandleMouseDown(POINT ptPx) {
    const float scale = static_cast<float>(m_dpi) / 96.0f;
    const float xDip = static_cast<float>(ptPx.x) / scale;
    const float yDip = static_cast<float>(ptPx.y) / scale;
    const int hit = HitTestDip(xDip, yDip);

    if (hit < 0 && yDip <= kHeaderHeightDip && m_pinned) {
        m_dragging = true;
        GetCursorPos(&m_dragStartScreen);
        const RECT rc = GetWindowRectScreen();
        m_dragWindowOrigin = POINT{rc.left, rc.top};
        SetCapture(m_hwnd);
        return;
    }

    m_pressedIndex = hit;
    if (hit >= 0 && m_buttons[static_cast<size_t>(hit)].row > 0) {
        m_selectedIndex = hit;
    }
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void CharacterPaletteWindow::HandleMouseUp(POINT ptPx) {
    if (m_dragging) {
        m_dragging = false;
        ReleaseCapture();
        if (m_onBoundsChanged) {
            m_onBoundsChanged(GetWindowRectScreen());
        }
        return;
    }

    const float scale = static_cast<float>(m_dpi) / 96.0f;
    const int hit = HitTestDip(static_cast<float>(ptPx.x) / scale, static_cast<float>(ptPx.y) / scale);
    const int pressed = m_pressedIndex;
    m_pressedIndex = -1;
    InvalidateRect(m_hwnd, nullptr, FALSE);

    if (hit >= 0 && hit == pressed && m_onAction) {
        m_onAction(m_buttons[static_cast<size_t>(hit)]);
    }
}

LRESULT CALLBACK CharacterPaletteWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<CharacterPaletteWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<CharacterPaletteWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;

        case WM_CAPTURECHANGED:
            self->m_dragging = false;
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

void CharacterPaletteWindow::Render() {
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
    m_rt->Clear(D2D1::ColorF(0x111827, 1.0f));

    ID2D1SolidColorBrush* borderBrush = nullptr;
    ID2D1SolidColorBrush* focusRingBrush = nullptr;
    ID2D1SolidColorBrush* headerLineBrush = nullptr;
    ID2D1SolidColorBrush* cardBrush = nullptr;
    ID2D1SolidColorBrush* hoverBrush = nullptr;
    ID2D1SolidColorBrush* pressBrush = nullptr;
    ID2D1SolidColorBrush* accentBrush = nullptr;
    ID2D1SolidColorBrush* accentHoverBrush = nullptr;
    ID2D1SolidColorBrush* pinActiveBrush = nullptr;
    ID2D1SolidColorBrush* textPrimary = nullptr;
    ID2D1SolidColorBrush* textMuted = nullptr;
    ID2D1SolidColorBrush* donateRoseBrush = nullptr;
    ID2D1SolidColorBrush* donateHoverBrush = nullptr;
    ID2D1SolidColorBrush* badgeHintBrush = nullptr;
    ID2D1SolidColorBrush* badgeBrush = nullptr;

    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x2B3548, 1.0f), &borderBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x38BDF8, 1.0f), &focusRingBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x1F2937, 1.0f), &headerLineBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x1E293B, 1.0f), &cardBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x334155, 1.0f), &hoverBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x475569, 1.0f), &pressBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x0F766E, 1.0f), &accentBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x14B8A6, 1.0f), &accentHoverBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x0284C7, 1.0f), &pinActiveBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0xF8FAFC, 1.0f), &textPrimary);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x94A3B8, 1.0f), &textMuted);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0xFB7185, 1.0f), &donateRoseBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0xBE185D, 1.0f), &donateHoverBrush);
    m_rt->CreateSolidColorBrush(D2D1::ColorF(0x64748B, 0.90f), &badgeHintBrush);
    m_rt->CreateSolidColorBrush(
        m_lang.category == LangCategory::Persian ? D2D1::ColorF(0x10B981, 1.0f) : D2D1::ColorF(0x0EA5E9, 1.0f),
        &badgeBrush);

    if (borderBrush) {
        m_rt->DrawRoundedRectangle(
            D2D1::RoundedRect(D2D1::RectF(0.5f, 0.5f, kWidthDip - 0.5f, kHeightDip - 0.5f), 10.0f, 10.0f),
            borderBrush, 1.2f);
    }

    if (m_titleFormat && textPrimary) {
        const wchar_t* title = L"FarsiTypeGuard";
        m_rt->DrawTextW(title, 14, m_titleFormat, D2D1::RectF(12.0f, 10.0f, 140.0f, 30.0f), textPrimary);
    }
    if (badgeBrush && m_smallFormat && textPrimary) {
        std::wstring status = m_lang.badgeText.empty() ? L"EN" : m_lang.badgeText;
        if (m_lang.category == LangCategory::Persian) {
            status += (m_lang.persianVariant == PersianLayoutVariant::Legacy) ? L" \u00B7 Legacy" : L" \u00B7 Standard";
        }
        const D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(D2D1::RectF(122.0f, 10.0f, 224.0f, 28.0f), 9.0f, 9.0f);
        m_rt->FillRoundedRectangle(pill, badgeBrush);
        m_rt->DrawTextW(status.c_str(), static_cast<UINT32>(status.size()), m_smallFormat,
                        D2D1::RectF(122.0f, 10.0f, 224.0f, 28.0f), textPrimary);
    }
    if (headerLineBrush) {
        m_rt->DrawLine(D2D1::Point2F(12.0f, 35.0f), D2D1::Point2F(kWidthDip - 12.0f, 35.0f), headerLineBrush, 1.0f);
    }

    for (size_t i = 0; i < m_buttons.size(); ++i) {
        const auto& btn = m_buttons[i];
        const bool isHovered = (static_cast<int>(i) == m_hoverIndex);
        const bool isPressed = (static_cast<int>(i) == m_pressedIndex);
        const bool isSelected = (static_cast<int>(i) == m_selectedIndex);

        ID2D1SolidColorBrush* bg = cardBrush;
        if (btn.isAccent) {
            bg = isPressed ? pressBrush : (isHovered ? accentHoverBrush : accentBrush);
        } else if (btn.action == PaletteActionType::OpenDonate) {
            bg = isPressed ? pressBrush : (isHovered ? donateHoverBrush : cardBrush);
        } else if (btn.action == PaletteActionType::TogglePin && m_pinned) {
            bg = pinActiveBrush;
        } else if (isPressed) {
            bg = pressBrush;
        } else if (isHovered) {
            bg = hoverBrush;
        }

        const float radius = btn.isHeaderControl ? 5.0f : 7.0f;
        const D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(btn.rectDip, radius, radius);
        if (bg) m_rt->FillRoundedRectangle(rr, bg);

        if (isSelected && !btn.isHeaderControl && focusRingBrush) {
            m_rt->DrawRoundedRectangle(rr, focusRingBrush, 1.6f);
        } else if (borderBrush && !btn.isHeaderControl) {
            m_rt->DrawRoundedRectangle(rr, borderBrush, 0.8f);
        }

        // Subtle tiny corner mnemonic badge on interactive buttons
        if (!btn.shortcutHint.empty() && m_badgeFormat) {
            ID2D1SolidColorBrush* hintColor = (isSelected || isHovered || btn.isAccent) ? textPrimary : badgeHintBrush;
            if (hintColor) {
                const D2D1_RECT_F badgeRect = D2D1::RectF(
                    btn.rectDip.left + 4.0f, btn.rectDip.top + 2.0f,
                    btn.rectDip.right - 3.0f, btn.rectDip.top + 13.0f);
                m_rt->DrawTextW(btn.shortcutHint.c_str(), static_cast<UINT32>(btn.shortcutHint.size()),
                                m_badgeFormat, badgeRect, hintColor);
            }
        }

        IDWriteTextFormat* fmt = (btn.isHeaderControl || btn.isAccent || btn.label.size() > 2) ? m_smallFormat : m_btnFormat;
        ID2D1SolidColorBrush* fg = (btn.action == PaletteActionType::OpenDonate && !isHovered && !isPressed && donateRoseBrush)
            ? donateRoseBrush
            : textPrimary;
        if (fmt && fg) {
            D2D1_RECT_F labelRect = btn.rectDip;
            if (!btn.shortcutHint.empty() && !btn.isAccent) {
                labelRect.top += 5.0f;
            }
            m_rt->DrawTextW(btn.label.c_str(), static_cast<UINT32>(btn.label.size()), fmt, labelRect, fg);
        }
    }

    if (headerLineBrush) {
        m_rt->DrawLine(D2D1::Point2F(12.0f, 202.0f), D2D1::Point2F(kWidthDip - 12.0f, 202.0f), headerLineBrush, 1.0f);
    }
    if (m_footerFormat && textMuted) {
        const int activeIdx = (m_hoverIndex >= 0) ? m_hoverIndex : m_selectedIndex;
        std::wstring footer = L"\u0631\u0648\u06CC \u0647\u0631 \u062F\u06A9\u0645\u0647 \u06A9\u0644\u06CC\u06A9 \u06CC\u0627 \u06A9\u0644\u06CC\u062F \u0645\u06CC\u0627\u0646\u0628\u0631 \u0631\u0627 \u0628\u0632\u0646\u06CC\u062F";
        if (activeIdx >= 0 && activeIdx < static_cast<int>(m_buttons.size())) {
            const auto& item = m_buttons[static_cast<size_t>(activeIdx)];
            footer = item.tooltipFa + L"  [" + item.codeHint + L"]";
        }
        m_rt->DrawTextW(
            footer.c_str(), static_cast<UINT32>(footer.size()), m_footerFormat,
            D2D1::RectF(12.0f, 205.0f, kWidthDip - 12.0f, 229.0f),
            activeIdx >= 0 ? textPrimary : textMuted);
    }
    if (m_hintBarFormat && textMuted && !m_shortcutHintBar.empty()) {
        ID2D1SolidColorBrush* hintBgBrush = nullptr;
        m_rt->CreateSolidColorBrush(D2D1::ColorF(0x162032, 1.0f), &hintBgBrush);
        if (hintBgBrush) {
            m_rt->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(12.0f, 232.0f, kWidthDip - 12.0f, 258.0f), 5.0f, 5.0f),
                hintBgBrush);
            hintBgBrush->Release();
        }
        m_rt->DrawTextW(
            m_shortcutHintBar.c_str(), static_cast<UINT32>(m_shortcutHintBar.size()),
            m_hintBarFormat,
            D2D1::RectF(16.0f, 232.0f, kWidthDip - 16.0f, 258.0f),
            textMuted);
    }

    auto safeRelease = [](auto*& p) {
        if (p) { p->Release(); p = nullptr; }
    };
    safeRelease(borderBrush);
    safeRelease(focusRingBrush);
    safeRelease(headerLineBrush);
    safeRelease(cardBrush);
    safeRelease(hoverBrush);
    safeRelease(pressBrush);
    safeRelease(accentBrush);
    safeRelease(accentHoverBrush);
    safeRelease(pinActiveBrush);
    safeRelease(textPrimary);
    safeRelease(textMuted);
    safeRelease(donateRoseBrush);
    safeRelease(donateHoverBrush);
    safeRelease(badgeHintBrush);
    safeRelease(badgeBrush);

    if (m_rt->EndDraw() == D2DERR_RECREATE_TARGET) {
        m_rt->Release();
        m_rt = nullptr;
    }
}

} // namespace ftg::ui
