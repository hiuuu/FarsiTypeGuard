#include "overlay/CaretIndicatorWindow.h"
#include "overlay/CaretResolver.h"
#include <algorithm>
#include <cmath>

namespace ftg::overlay {

namespace {
constexpr wchar_t kClassName[] = L"FarsiTypeGuard_CaretPill";
} // namespace

CaretIndicatorWindow::~CaretIndicatorWindow() {
    Destroy();
}

bool CaretIndicatorWindow::Create(HINSTANCE hInstance, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory) {
    m_d2dFactory = d2dFactory;
    m_dwriteFactory = dwriteFactory;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &CaretIndicatorWindow::WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kClassName,
        L"",
        WS_POPUP,
        0, 0, 44, 24,
        nullptr, nullptr, hInstance, this);
    if (!m_hwnd) return false;

    const D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.0f, 96.0f);
    m_d2dFactory->CreateDCRenderTarget(&props, &m_dcTarget);

    m_dwriteFactory->CreateTextFormat(
        L"Segoe UI",
        nullptr,
        DWRITE_FONT_WEIGHT_SEMI_BOLD,
        DWRITE_FONT_STYLE_NORMAL,
        DWRITE_FONT_STRETCH_NORMAL,
        12.5f,
        L"fa-IR",
        &m_textFormat);
    if (m_textFormat) {
        m_textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
        m_textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        m_textFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    }

    return m_dcTarget != nullptr && m_textFormat != nullptr;
}

void CaretIndicatorWindow::Destroy() {
    if (m_hwnd) {
        KillTimer(m_hwnd, kHoldTimerId);
        KillTimer(m_hwnd, kFadeTimerId);
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    if (m_textFormat) {
        m_textFormat->Release();
        m_textFormat = nullptr;
    }
    if (m_dcTarget) {
        m_dcTarget->Release();
        m_dcTarget = nullptr;
    }
}

LRESULT CALLBACK CaretIndicatorWindow::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<CaretIndicatorWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = static_cast<CaretIndicatorWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    if (self) {
        switch (msg) {
            case WM_TIMER:
                self->OnTimer(wParam);
                return 0;
            case WM_MOUSEACTIVATE:
                return MA_NOACTIVATE;
            default:
                break;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void CaretIndicatorWindow::ShowLanguagePill(const DetectedLanguage& lang, const CaretPosition& caret, int fadeDelayMs) {
    D2D1_COLOR_F bg;
    if (lang.category == LangCategory::Persian) {
        // Emerald green #10B981
        bg = D2D1::ColorF(0x10B981, 0.94f);
    } else if (lang.category == LangCategory::English) {
        // Electric blue #0EA5E9
        bg = D2D1::ColorF(0x0EA5E9, 0.94f);
    } else {
        bg = D2D1::ColorF(0x64748B, 0.94f);
    }
    ShowBadge(lang.badgeText, bg, caret, fadeDelayMs);
}

void CaretIndicatorWindow::ShowConversionBadge(const std::wstring& message, bool targetIsPersian, const CaretPosition& caret, int fadeDelayMs) {
    const D2D1_COLOR_F bg = targetIsPersian
        ? D2D1::ColorF(0x10B981, 0.96f)
        : D2D1::ColorF(0x0EA5E9, 0.96f);
    ShowBadge(message, bg, caret, fadeDelayMs);
}

void CaretIndicatorWindow::ShowBadge(const std::wstring& text, D2D1_COLOR_F bgColor, const CaretPosition& caret, int fadeDelayMs) {
    if (!m_hwnd || !m_dcTarget || !m_textFormat) return;

    KillTimer(m_hwnd, kHoldTimerId);
    KillTimer(m_hwnd, kFadeTimerId);

    m_text = text;
    m_bgColor = bgColor;
    m_dpi = caret.dpi > 0 ? caret.dpi : 96;
    const float scale = static_cast<float>(m_dpi) / 96.0f;

    // Measure text width using DirectWrite for crisp sizing
    IDWriteTextLayout* layout = nullptr;
    float dipW = 36.0f;
    if (SUCCEEDED(m_dwriteFactory->CreateTextLayout(
            m_text.c_str(), static_cast<UINT32>(m_text.size()),
            m_textFormat, 300.0f, 32.0f, &layout)) && layout) {
        DWRITE_TEXT_METRICS metrics{};
        if (SUCCEEDED(layout->GetMetrics(&metrics))) {
            dipW = std::max(36.0f, metrics.widthIncludingTrailingWhitespace + 18.0f);
        }
        layout->Release();
    }

    constexpr float dipH = 22.0f;
    m_widthPx = static_cast<int>(std::lround(dipW * scale));
    m_heightPx = static_cast<int>(std::lround(dipH * scale));

    const POINT pos = CaretResolver::ComputeClampedPopupOrigin(caret, m_widthPx, m_heightPx, static_cast<int>(6 * scale));
    SetWindowPos(m_hwnd, HWND_TOPMOST, pos.x, pos.y, m_widthPx, m_heightPx,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);

    m_currentAlpha = 250;
    RenderAndBlit(m_currentAlpha);

    SetTimer(m_hwnd, kHoldTimerId, static_cast<UINT>(std::max(300, fadeDelayMs)), nullptr);
}

void CaretIndicatorWindow::HideImmediate() {
    if (!m_hwnd) return;
    KillTimer(m_hwnd, kHoldTimerId);
    KillTimer(m_hwnd, kFadeTimerId);
    ShowWindow(m_hwnd, SW_HIDE);
}

void CaretIndicatorWindow::OnTimer(UINT_PTR id) {
    if (id == kHoldTimerId) {
        KillTimer(m_hwnd, kHoldTimerId);
        SetTimer(m_hwnd, kFadeTimerId, 28, nullptr);
    } else if (id == kFadeTimerId) {
        if (m_currentAlpha <= 32) {
            HideImmediate();
            return;
        }
        m_currentAlpha = static_cast<BYTE>(m_currentAlpha - 32);
        RenderAndBlit(m_currentAlpha);
    }
}

void CaretIndicatorWindow::RenderAndBlit(BYTE alpha) {
    if (!m_hwnd || !m_dcTarget || !m_textFormat) return;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = m_widthPx;
    bmi.bmiHeader.biHeight = -m_heightPx; // Top-down DIB
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC screenDc = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(screenDc);
    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(screenDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dib) {
        DeleteDC(memDc);
        ReleaseDC(nullptr, screenDc);
        return;
    }

    HGDIOBJ oldBmp = SelectObject(memDc, dib);
    const RECT rc{0, 0, m_widthPx, m_heightPx};
    m_dcTarget->SetDpi(static_cast<float>(m_dpi), static_cast<float>(m_dpi));

    if (SUCCEEDED(m_dcTarget->BindDC(memDc, &rc))) {
        m_dcTarget->BeginDraw();
        m_dcTarget->Clear(D2D1::ColorF(0, 0.0f));

        const float scale = static_cast<float>(m_dpi) / 96.0f;
        const float dipW = static_cast<float>(m_widthPx) / scale;
        const float dipH = static_cast<float>(m_heightPx) / scale;

        const D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(
            D2D1::RectF(1.0f, 1.0f, dipW - 1.0f, dipH - 1.0f),
            (dipH - 2.0f) * 0.5f,
            (dipH - 2.0f) * 0.5f);

        ID2D1SolidColorBrush* bgBrush = nullptr;
        ID2D1SolidColorBrush* borderBrush = nullptr;
        ID2D1SolidColorBrush* textBrush = nullptr;

        m_dcTarget->CreateSolidColorBrush(m_bgColor, &bgBrush);
        m_dcTarget->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 0.25f), &borderBrush);
        m_dcTarget->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &textBrush);

        if (bgBrush) m_dcTarget->FillRoundedRectangle(pill, bgBrush);
        if (borderBrush) m_dcTarget->DrawRoundedRectangle(pill, borderBrush, 1.0f);
        if (textBrush) {
            m_dcTarget->DrawTextW(
                m_text.c_str(),
                static_cast<UINT32>(m_text.size()),
                m_textFormat,
                D2D1::RectF(2.0f, 0.5f, dipW - 2.0f, dipH - 0.5f),
                textBrush);
        }

        if (bgBrush) bgBrush->Release();
        if (borderBrush) borderBrush->Release();
        if (textBrush) textBrush->Release();

        m_dcTarget->EndDraw();
    }

    POINT ptSrc{0, 0};
    SIZE sz{m_widthPx, m_heightPx};
    BLENDFUNCTION bf{};
    bf.BlendOp = AC_SRC_OVER;
    bf.SourceConstantAlpha = alpha;
    bf.AlphaFormat = AC_SRC_ALPHA;

    UpdateLayeredWindow(m_hwnd, screenDc, nullptr, &sz, memDc, &ptSrc, 0, &bf, ULW_ALPHA);

    SelectObject(memDc, oldBmp);
    DeleteObject(dib);
    DeleteDC(memDc);
    ReleaseDC(nullptr, screenDc);
}

} // namespace ftg::overlay
