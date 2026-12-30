#pragma once

#include "core/Types.h"
#include <windows.h>
#include <atomic>

namespace ftg::input {

/// Event-driven WinEvent + low-level keyboard/mouse monitor with zero idle polling.
class EventMonitor {
public:
    EventMonitor() = default;
    ~EventMonitor();

    EventMonitor(const EventMonitor&) = delete;
    EventMonitor& operator=(const EventMonitor&) = delete;

    bool Start(HWND notifyHwnd, HINSTANCE hInstance, const AppConfig& cfg);
    void Stop();

    void ApplyConfig(const AppConfig& cfg) noexcept;
    void ArmTypingStartCue() noexcept { m_typingStartCueArmed.store(true); }
    void SetPaletteState(bool visible, bool pinned, const RECT& paletteRect);

    /// Returns true if a recent left-click occurred (within maxAgeMs) and outputs its screen coordinates.
    [[nodiscard]] bool TryGetLastClickAnchor(POINT& outPt, ULONGLONG maxAgeMs = 120000) const noexcept;

private:
    static void CALLBACK WinEventProc(
        HWINEVENTHOOK hWinEventHook,
        DWORD event,
        HWND hwnd,
        LONG idObject,
        LONG idChild,
        DWORD idEventThread,
        DWORD dwmsEventTime);

    static LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam);
    static bool IsPaletteNavigableKey(DWORD vkCode) noexcept;
    static bool IsPrintableTypingKey(DWORD vkCode) noexcept;
    static void SendMenuMaskKey() noexcept;
    static void SendRealCapsLockToggle(bool lShiftDown, bool rShiftDown) noexcept;

    static EventMonitor* s_instance;

    HWND m_notifyHwnd = nullptr;
    HINSTANCE m_hInstance = nullptr;
    HWINEVENTHOOK m_fgHook = nullptr;
    HWINEVENTHOOK m_focusHook = nullptr;
    HHOOK m_kbdHook = nullptr;
    HHOOK m_mouseHook = nullptr;

    std::atomic<ULONGLONG> m_lastKeyTick{0};
    std::atomic<ULONGLONG> m_typingIdleThresholdMs{5000};
    std::atomic<bool> m_typingStartCueArmed{true};
    HWND m_lastEventFocusHwnd = nullptr;

    std::atomic<bool> m_capsLockSwitchEnabled{true};
    std::atomic<bool> m_ctrlCapsConvert{true};
    std::atomic<bool> m_altCapsPalette{true};
    std::atomic<bool> m_rightCtrlTapPalette{true};

    // Caps Lock state (hook thread only)
    bool m_capsPhysicallyDown = false;
    bool m_capsSwallowed = false;
    ULONGLONG m_lastCapsDownTick = 0;

    // Right Ctrl tap-only state (hook thread only)
    bool m_rctrlPending = false;
    bool m_rctrlDirty = false;
    ULONGLONG m_rctrlDownTick = 0;

    std::atomic<bool> m_paletteVisible{false};
    std::atomic<bool> m_palettePinned{false};
    std::atomic<bool> m_paletteKbdNavActive{false};
    RECT m_paletteRect{};
    bool m_swallowedVks[256]{};

    std::atomic<LONG> m_lastClickX{0};
    std::atomic<LONG> m_lastClickY{0};
    std::atomic<ULONGLONG> m_lastClickTick{0};
};

} // namespace ftg::input
