#pragma once

#include "core/Types.h"
#include <windows.h>
#include <atomic>
#include <mutex>
#include <thread>

namespace ftg::overlay {

/// 4-tier cascading DPI-aware caret position resolver:
///   1. GetGUIThreadInfo (hwndCaret + rcCaret)
///   2. UI Automation (with optional light accessibility wake on Chromium/Electron, < 25 ms timeout)
///   3. MSAA (AccessibleObjectFromWindow OBJID_CARET -> accLocation)
///   4. Last Click Anchor inside active window -> Mouse cursor fallback
class CaretResolver {
public:
    CaretResolver() = default;
    ~CaretResolver();

    CaretResolver(const CaretResolver&) = delete;
    CaretResolver& operator=(const CaretResolver&) = delete;

    void Initialize();
    void Shutdown();

    [[nodiscard]] CaretPosition Resolve(
        HWND focusHwnd,
        DWORD focusThreadId,
        const POINT* lastClickAnchor = nullptr,
        DWORD uiaTimeoutMs = 24);

    /// Clamps a popup size (width, height) near caretRect within the monitor's work area.
    [[nodiscard]] static POINT ComputeClampedPopupOrigin(
        const CaretPosition& caret,
        int widthPx,
        int heightPx,
        int yOffsetPx = 8);

private:
    static bool TryGuiThreadInfo(DWORD tid, CaretPosition& out);
    static bool TryMsaa(HWND focusHwnd, CaretPosition& out);
    static bool TryLastClickAnchor(HWND focusHwnd, const POINT* lastClickAnchor, CaretPosition& out);

    void UiaWorkerMain();
    bool TryUiaWithTimeout(HWND focusHwnd, DWORD timeoutMs, CaretPosition& out);

    std::thread m_uiaThread;
    HANDLE m_reqEvent = nullptr;
    HANDLE m_doneEvent = nullptr;
    std::atomic<bool> m_stopping{false};

    std::mutex m_reqMutex;
    HWND m_reqHwnd = nullptr;
    uint64_t m_reqSeq = 0;

    std::mutex m_resMutex;
    CaretPosition m_resPos{};
    uint64_t m_resSeq = 0;
};

} // namespace ftg::overlay
