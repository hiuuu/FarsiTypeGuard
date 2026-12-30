#pragma once

#include "core/Types.h"
#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace ftg::ui {

enum class PaletteActionType {
    InsertText = 0,
    SmartWrapGuillemets,
    ConvertSelection,
    TogglePin,
    OpenHelp,
    OpenDonate,
    Close
};

struct PaletteButton {
    int id = 0;
    int row = 0; // 0 = header, 1..3 = interactive grid rows
    D2D1_RECT_F rectDip{};
    std::wstring label;
    std::wstring insertText;
    std::wstring tooltipFa;
    std::wstring codeHint;
    std::wstring shortcutHint;
    UINT shortcutVk = 0;
    PaletteActionType action = PaletteActionType::InsertText;
    bool isAccent = false;
    bool isHeaderControl = false;
};

/// Non-activating (WS_EX_NOACTIVATE) dark-mode Direct2D + DirectWrite Persian Unicode Character Palette.
class CharacterPaletteWindow {
public:
    using ActionCallback = std::function<void(const PaletteButton&)>;
    using BoundsChangedCallback = std::function<void(const RECT&)>;

    CharacterPaletteWindow() = default;
    ~CharacterPaletteWindow();

    CharacterPaletteWindow(const CharacterPaletteWindow&) = delete;
    CharacterPaletteWindow& operator=(const CharacterPaletteWindow&) = delete;

    bool Create(
        HINSTANCE hInstance,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        ActionCallback onAction,
        BoundsChangedCallback onBoundsChanged = nullptr);
    void Destroy();

    void ShowNearCaret(const DetectedLanguage& lang, const CaretPosition& caret, const AppConfig& cfg);
    void UpdateLanguage(const DetectedLanguage& lang);
    void Hide();

    /// Handles intercepted keyboard navigation & mnemonics while palette is visible.
    bool HandleKey(UINT vkCode);

    [[nodiscard]] HWND GetHwnd() const noexcept { return m_hwnd; }
    [[nodiscard]] bool IsVisible() const noexcept;
    [[nodiscard]] bool IsPinned() const noexcept { return m_pinned; }
    void SetPinned(bool pinned);
    [[nodiscard]] RECT GetWindowRectScreen() const noexcept;

private:
    static constexpr float kWidthDip = 436.0f;
    static constexpr float kHeightDip = 268.0f;
    static constexpr float kHeaderHeightDip = 36.0f;

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void BuildLayout();
    void Render();
    void HandleMouseMove(POINT ptPx);
    void HandleMouseDown(POINT ptPx);
    void HandleMouseUp(POINT ptPx);
    void MoveSelectionByArrow(UINT arrowVk);
    int HitTestDip(float xDip, float yDip) const;

    HWND m_hwnd = nullptr;
    ID2D1Factory* m_d2dFactory = nullptr;
    IDWriteFactory* m_dwriteFactory = nullptr;
    ID2D1HwndRenderTarget* m_rt = nullptr;
    IDWriteTextFormat* m_titleFormat = nullptr;
    IDWriteTextFormat* m_btnFormat = nullptr;
    IDWriteTextFormat* m_smallFormat = nullptr;
    IDWriteTextFormat* m_badgeFormat = nullptr;
    IDWriteTextFormat* m_footerFormat = nullptr;
    IDWriteTextFormat* m_hintBarFormat = nullptr;

    ActionCallback m_onAction;
    BoundsChangedCallback m_onBoundsChanged;
    std::vector<PaletteButton> m_buttons;
    DetectedLanguage m_lang{};
    std::wstring m_shortcutHintBar;

    UINT m_dpi = 96;
    int m_hoverIndex = -1;
    int m_pressedIndex = -1;
    int m_selectedIndex = -1;
    bool m_pinned = false;
    bool m_trackingLeave = false;

    // Manual non-activating drag state when pinned
    bool m_dragging = false;
    POINT m_dragStartScreen{};
    POINT m_dragWindowOrigin{};
};

} // namespace ftg::ui
