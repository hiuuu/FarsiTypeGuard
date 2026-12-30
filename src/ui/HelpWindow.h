#pragma once

#include "core/Types.h"
#include <d2d1.h>
#include <dwrite.h>
#include <windows.h>
#include <functional>
#include <string>
#include <vector>

namespace ftg::ui {

enum class HelpTab {
    ShortcutsGuide = 0,
    DonateLicense = 1
};

/// Lightweight, dark-mode Direct2D/DirectWrite Help, Shortcuts, Donate & MIT License window.
/// Creates D2D/DWrite resources lazily on open and releases all GPU/RAM resources on close.
class HelpWindow {
public:
    using OpenConfigCallback = std::function<void()>;

    HelpWindow() = default;
    ~HelpWindow();

    HelpWindow(const HelpWindow&) = delete;
    HelpWindow& operator=(const HelpWindow&) = delete;

    void Initialize(
        HINSTANCE hInstance,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        OpenConfigCallback onOpenConfig);

    void Show(const AppConfig& cfg, HelpTab initialTab = HelpTab::ShortcutsGuide);
    void Close();
    [[nodiscard]] bool IsOpen() const noexcept;

private:
    enum class ButtonAction {
        Close = 0,
        OpenConfig,
        TabShortcuts,
        TabDonate,
        OpenGitHub,
        OpenWebsite,
        OpenDonatePage,
        CopyTrc20,
        CopyErc20
    };

    enum class ButtonStyle {
        Normal = 0,
        Accent,
        Tab,
        DonateAccent,
        CopiedSuccess
    };

    struct HelpButton {
        D2D1_RECT_F rectDip{};
        std::wstring label;
        ButtonAction action = ButtonAction::Close;
        ButtonStyle style = ButtonStyle::Normal;
        HelpTab visibleTab = HelpTab::ShortcutsGuide;
        bool alwaysVisible = false;
    };

    static constexpr float kWidthDip = 684.0f;
    static constexpr float kHeightDip = 594.0f;
    static constexpr float kHeaderHeightDip = 46.0f;
    static constexpr UINT_PTR kCopyResetTimerId = 301;

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    bool EnsureTextFormats();
    void ReleaseResources();
    void BuildButtons();
    void Render();
    void RenderShortcutsTab(
        ID2D1SolidColorBrush* borderBrush,
        ID2D1SolidColorBrush* cardBrush,
        ID2D1SolidColorBrush* cellBrush,
        ID2D1SolidColorBrush* keyPillBrush,
        ID2D1SolidColorBrush* dividerBrush,
        ID2D1SolidColorBrush* textPrimary,
        ID2D1SolidColorBrush* textMuted,
        ID2D1SolidColorBrush* textAccent);
    void RenderDonateTab(
        ID2D1SolidColorBrush* borderBrush,
        ID2D1SolidColorBrush* cardBrush,
        ID2D1SolidColorBrush* cellBrush,
        ID2D1SolidColorBrush* keyPillBrush,
        ID2D1SolidColorBrush* dividerBrush,
        ID2D1SolidColorBrush* textPrimary,
        ID2D1SolidColorBrush* textMuted,
        ID2D1SolidColorBrush* textAccent,
        ID2D1SolidColorBrush* donateRoseBrush);

    int HitTestDip(float xDip, float yDip) const;
    void HandleMouseMove(POINT ptPx);
    void HandleMouseDown(POINT ptPx);
    void HandleMouseUp(POINT ptPx);
    void ExecuteButtonAction(ButtonAction action);

    HINSTANCE m_hInstance = nullptr;
    ID2D1Factory* m_d2dFactory = nullptr;
    IDWriteFactory* m_dwriteFactory = nullptr;
    OpenConfigCallback m_onOpenConfig;
    bool m_classRegistered = false;

    HWND m_hwnd = nullptr;
    ID2D1HwndRenderTarget* m_rt = nullptr;
    IDWriteTextFormat* m_titleFormat = nullptr;
    IDWriteTextFormat* m_sectionFormat = nullptr;
    IDWriteTextFormat* m_bodyFormat = nullptr;
    IDWriteTextFormat* m_rtlFormat = nullptr;
    IDWriteTextFormat* m_badgeFormat = nullptr;
    IDWriteTextFormat* m_monoFormat = nullptr;
    IDWriteTextFormat* m_btnFormat = nullptr;

    AppConfig m_cfg{};
    HelpTab m_activeTab = HelpTab::ShortcutsGuide;
    int m_copiedKind = 0; // 0 = none, 1 = TRC20, 2 = ERC20
    std::vector<HelpButton> m_buttons;
    UINT m_dpi = 96;
    int m_hoverIndex = -1;
    int m_pressedIndex = -1;
    bool m_trackingLeave = false;
};

} // namespace ftg::ui
