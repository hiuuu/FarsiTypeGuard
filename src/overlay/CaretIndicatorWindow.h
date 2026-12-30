#pragma once

#include "core/Types.h"
#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <string>

namespace ftg::overlay {

/// Layered, click-through, non-activating Direct2D/DirectWrite caret pill indicator.
class CaretIndicatorWindow {
public:
    CaretIndicatorWindow() = default;
    ~CaretIndicatorWindow();

    CaretIndicatorWindow(const CaretIndicatorWindow&) = delete;
    CaretIndicatorWindow& operator=(const CaretIndicatorWindow&) = delete;

    bool Create(HINSTANCE hInstance, ID2D1Factory* d2dFactory, IDWriteFactory* dwriteFactory);
    void Destroy();

    void ShowLanguagePill(const DetectedLanguage& lang, const CaretPosition& caret, int fadeDelayMs);
    void ShowConversionBadge(const std::wstring& message, bool targetIsPersian, const CaretPosition& caret, int fadeDelayMs = 1500);
    void HideImmediate();

private:
    static constexpr UINT_PTR kHoldTimerId = 101;
    static constexpr UINT_PTR kFadeTimerId = 102;

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void ShowBadge(const std::wstring& text, D2D1_COLOR_F bgColor, const CaretPosition& caret, int fadeDelayMs);
    void RenderAndBlit(BYTE alpha);
    void OnTimer(UINT_PTR id);

    HWND m_hwnd = nullptr;
    ID2D1Factory* m_d2dFactory = nullptr;
    IDWriteFactory* m_dwriteFactory = nullptr;
    ID2D1DCRenderTarget* m_dcTarget = nullptr;
    IDWriteTextFormat* m_textFormat = nullptr;

    std::wstring m_text;
    D2D1_COLOR_F m_bgColor{0.063f, 0.725f, 0.506f, 1.0f};
    UINT m_dpi = 96;
    int m_widthPx = 44;
    int m_heightPx = 24;
    BYTE m_currentAlpha = 245;
};

} // namespace ftg::overlay
