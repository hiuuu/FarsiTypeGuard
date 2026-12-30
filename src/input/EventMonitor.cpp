#include "input/EventMonitor.h"
#include "core/Types.h"
#include <algorithm>
#include <vector>

namespace ftg::input {

EventMonitor* EventMonitor::s_instance = nullptr;

EventMonitor::~EventMonitor() {
    Stop();
}

bool EventMonitor::Start(HWND notifyHwnd, HINSTANCE hInstance, const AppConfig& cfg) {
    s_instance = this;
    m_notifyHwnd = notifyHwnd;
    m_hInstance = hInstance;
    ApplyConfig(cfg);
    m_lastKeyTick.store(GetTickCount64());
    m_typingStartCueArmed.store(true);

    m_fgHook = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
        nullptr, &EventMonitor::WinEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    m_focusHook = SetWinEventHook(
        EVENT_OBJECT_FOCUS, EVENT_OBJECT_FOCUS,
        nullptr, &EventMonitor::WinEventProc, 0, 0,
        WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);

    m_kbdHook = SetWindowsHookExW(WH_KEYBOARD_LL, &EventMonitor::LowLevelKeyboardProc, hInstance, 0);
    m_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, &EventMonitor::LowLevelMouseProc, hInstance, 0);
    return m_kbdHook != nullptr;
}

void EventMonitor::ApplyConfig(const AppConfig& cfg) noexcept {
    m_typingIdleThresholdMs.store(static_cast<ULONGLONG>(std::clamp(cfg.typingIdleThresholdMs, 300, 120000)));
    m_capsLockSwitchEnabled.store(cfg.capsLockSwitchEnabled);
    m_ctrlCapsConvert.store(cfg.ctrlCapsConvert);
    m_altCapsPalette.store(cfg.altCapsPalette);
    m_rightCtrlTapPalette.store(cfg.rightCtrlTapPalette);
}

void EventMonitor::Stop() {
    if (m_mouseHook) {
        UnhookWindowsHookEx(m_mouseHook);
        m_mouseHook = nullptr;
    }
    if (m_kbdHook) {
        UnhookWindowsHookEx(m_kbdHook);
        m_kbdHook = nullptr;
    }
    if (m_fgHook) {
        UnhookWinEvent(m_fgHook);
        m_fgHook = nullptr;
    }
    if (m_focusHook) {
        UnhookWinEvent(m_focusHook);
        m_focusHook = nullptr;
    }
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

void EventMonitor::SetPaletteState(bool visible, bool pinned, const RECT& paletteRect) {
    m_paletteRect = paletteRect;
    m_paletteVisible.store(visible);
    m_palettePinned.store(pinned);
    m_paletteKbdNavActive.store(visible);
    if (!visible) {
        for (bool& s : m_swallowedVks) s = false;
    }
}

bool EventMonitor::TryGetLastClickAnchor(POINT& outPt, ULONGLONG maxAgeMs) const noexcept {
    const ULONGLONG tick = m_lastClickTick.load();
    if (tick == 0) return false;
    if (GetTickCount64() - tick > maxAgeMs) return false;
    outPt.x = m_lastClickX.load();
    outPt.y = m_lastClickY.load();
    return true;
}

bool EventMonitor::IsPaletteNavigableKey(DWORD vkCode) noexcept {
    switch (vkCode) {
        case VK_ESCAPE:
        case VK_RETURN:
        case VK_TAB:
        case VK_SPACE:
        case VK_F1:
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
        case 'K':
        case 'M':
        case 'W':
        case 'A':
        case 'D':
        case 'S':
        case 'Q':
        case 'F':
        case 'X':
        case 'N':
        case 'G':
        case 'R':
        case '1':
        case '2':
        case '3':
        case VK_OEM_4:      // [
        case VK_OEM_6:      // ]
        case VK_OEM_MINUS:  // -
        case VK_OEM_PERIOD: // .
            return true;
        default:
            return false;
    }
}

bool EventMonitor::IsPrintableTypingKey(DWORD vkCode) noexcept {
    if (vkCode >= 'A' && vkCode <= 'Z') return true;
    if (vkCode >= '0' && vkCode <= '9') return true;
    if (vkCode >= VK_OEM_1 && vkCode <= VK_OEM_3) return true;
    if (vkCode >= VK_OEM_4 && vkCode <= VK_OEM_8) return true;
    if (vkCode == VK_OEM_102) return true;
    if (vkCode >= VK_MULTIPLY && vkCode <= VK_DIVIDE) return true;
    if (vkCode >= VK_NUMPAD0 && vkCode <= VK_NUMPAD9) {
        return (GetKeyState(VK_NUMLOCK) & 1) != 0;
    }
    return false;
}

void EventMonitor::SendMenuMaskKey() noexcept {
    INPUT mask[2]{};
    mask[0].type = INPUT_KEYBOARD;
    mask[0].ki.wVk = 0xE8; // Harmless unassigned VK to cancel Alt menu-bar focus activation
    mask[0].ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;

    mask[1].type = INPUT_KEYBOARD;
    mask[1].ki.wVk = 0xE8;
    mask[1].ki.dwFlags = KEYEVENTF_KEYUP;
    mask[1].ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;
    SendInput(2, mask, sizeof(INPUT));
}

void EventMonitor::SendRealCapsLockToggle(bool lShiftDown, bool rShiftDown) noexcept {
    std::vector<INPUT> inputs;
    inputs.reserve(6);

    auto pushKey = [&inputs](WORD vk, WORD scan, DWORD flags) {
        INPUT in{};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = vk;
        in.ki.wScan = scan;
        in.ki.dwFlags = flags;
        in.ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;
        inputs.push_back(in);
    };

    if (lShiftDown) pushKey(VK_LSHIFT, 0, KEYEVENTF_KEYUP);
    if (rShiftDown) pushKey(VK_RSHIFT, 0, KEYEVENTF_KEYUP);

    const WORD capsScan = static_cast<WORD>(MapVirtualKeyW(VK_CAPITAL, MAPVK_VK_TO_VSC));
    pushKey(VK_CAPITAL, capsScan, 0);
    pushKey(VK_CAPITAL, capsScan, KEYEVENTF_KEYUP);

    if (lShiftDown) pushKey(VK_LSHIFT, 0, 0);
    if (rShiftDown) pushKey(VK_RSHIFT, 0, 0);

    SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
}

void CALLBACK EventMonitor::WinEventProc(
    HWINEVENTHOOK,
    DWORD event,
    HWND hwnd,
    LONG idObject,
    LONG,
    DWORD,
    DWORD) {
    auto* self = s_instance;
    if (!self || !self->m_notifyHwnd) return;

    if (event == EVENT_SYSTEM_FOREGROUND || (event == EVENT_OBJECT_FOCUS && idObject == OBJID_CLIENT)) {
        if (event == EVENT_SYSTEM_FOREGROUND) {
            self->m_typingStartCueArmed.store(true);
            self->m_lastEventFocusHwnd = hwnd;
        } else {
            const ULONGLONG sinceLastKey = GetTickCount64() - self->m_lastKeyTick.load();
            if (hwnd != self->m_lastEventFocusHwnd || sinceLastKey >= 500ULL) {
                self->m_typingStartCueArmed.store(true);
            }
            self->m_lastEventFocusHwnd = hwnd;
        }
        PostMessageW(self->m_notifyHwnd, WM_APP_FOCUS_OR_LAYOUT, static_cast<WPARAM>(event), reinterpret_cast<LPARAM>(hwnd));
    }
}

LRESULT CALLBACK EventMonitor::LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    auto* self = s_instance;
    if (nCode == HC_ACTION && self && self->m_notifyHwnd) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);

        // Cleanly ignore FarsiTypeGuard's own injected SendInput events
        if (kb->dwExtraInfo == ftg::kInjectedExtraInfoMagic) {
            return CallNextHookEx(nullptr, nCode, wParam, lParam);
        }

        const bool isKeyDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        const bool isKeyUp = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);
        const bool altDown = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
        const bool ctrlDown = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
        const bool lCtrlDown = (GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0;
        const bool lShiftDown = (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;
        const bool rShiftDown = (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;
        const bool shiftDown = lShiftDown || rShiftDown || ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
        const bool winDown = ((GetAsyncKeyState(VK_LWIN) & 0x8000) != 0) || ((GetAsyncKeyState(VK_RWIN) & 0x8000) != 0);

        // 1. Tap-Only Right Ctrl (pass through 100% normally; toggle palette on clean <350ms release)
        if ((kb->flags & LLKHF_INJECTED) == 0) {
            if (kb->vkCode == VK_RCONTROL) {
                if (isKeyDown) {
                    if (!self->m_rctrlPending) {
                        self->m_rctrlPending = true;
                        self->m_rctrlDirty = (shiftDown || altDown || winDown || lCtrlDown);
                        self->m_rctrlDownTick = GetTickCount64();
                    }
                } else if (isKeyUp && self->m_rctrlPending) {
                    const ULONGLONG elapsed = GetTickCount64() - self->m_rctrlDownTick;
                    const bool trigger = self->m_rightCtrlTapPalette.load() && !self->m_rctrlDirty && (elapsed < 350ULL);
                    self->m_rctrlPending = false;
                    self->m_rctrlDirty = false;
                    if (trigger) {
                        PostMessageW(self->m_notifyHwnd, ftg::WM_APP_TOGGLE_PALETTE, 0, 0);
                    }
                }
            } else if (self->m_rctrlPending && isKeyDown) {
                self->m_rctrlDirty = true;
            }
        }

        // 2. Keyboard-first navigation & mnemonics while CharacterPaletteWindow is visible
        if (self->m_paletteVisible.load() && self->m_paletteKbdNavActive.load() && kb->vkCode < 256) {
            if (isKeyUp && self->m_swallowedVks[kb->vkCode]) {
                self->m_swallowedVks[kb->vkCode] = false;
                return 1;
            }
            if (isKeyDown && !ctrlDown && !altDown && !winDown && !shiftDown && IsPaletteNavigableKey(kb->vkCode)) {
                self->m_swallowedVks[kb->vkCode] = true;
                PostMessageW(self->m_notifyHwnd, WM_APP_PALETTE_KEY, static_cast<WPARAM>(kb->vkCode), 0);
                return 1;
            }
        }

        // 3. Ergonomic Caps Lock Family + OS Layout / Typing-Start detection (physical keys only)
        if ((kb->flags & LLKHF_INJECTED) == 0) {
            if (kb->vkCode == VK_CAPITAL) {
                if (isKeyUp) {
                    const bool swallow = self->m_capsSwallowed;
                    self->m_capsSwallowed = false;
                    self->m_capsPhysicallyDown = false;
                    if (swallow) {
                        return 1;
                    }
                } else if (isKeyDown) {
                    const ULONGLONG now = GetTickCount64();
                    if (self->m_capsPhysicallyDown && (now - self->m_lastCapsDownTick < 1500ULL)) {
                        self->m_lastCapsDownTick = now;
                        if (self->m_capsSwallowed) {
                            return 1;
                        }
                    } else {
                        self->m_capsPhysicallyDown = true;
                        self->m_lastCapsDownTick = now;
                        self->m_capsSwallowed = false;

                        if (!winDown) {
                            if (ctrlDown && !altDown && !shiftDown && self->m_ctrlCapsConvert.load()) {
                                self->m_capsSwallowed = true;
                                PostMessageW(self->m_notifyHwnd, ftg::WM_APP_TRIGGER_CONVERT, 0, 0);
                                return 1;
                            }
                            if (altDown && !ctrlDown && !shiftDown && self->m_altCapsPalette.load()) {
                                self->m_capsSwallowed = true;
                                SendMenuMaskKey();
                                PostMessageW(self->m_notifyHwnd, ftg::WM_APP_TOGGLE_PALETTE, 0, 0);
                                return 1;
                            }
                            if (shiftDown && !ctrlDown && !altDown && self->m_capsLockSwitchEnabled.load()) {
                                self->m_capsSwallowed = true;
                                SendRealCapsLockToggle(lShiftDown, rShiftDown);
                                return 1;
                            }
                            if (!ctrlDown && !altDown && !shiftDown && self->m_capsLockSwitchEnabled.load()) {
                                self->m_capsSwallowed = true;
                                PostMessageW(self->m_notifyHwnd, ftg::WM_APP_SWITCH_LANGUAGE, 0, 0);
                                return 1;
                            }
                        }
                    }
                }
            }

            const bool layoutCombo =
                (isKeyUp && (kb->vkCode == VK_LSHIFT || kb->vkCode == VK_RSHIFT || kb->vkCode == VK_LMENU || kb->vkCode == VK_RMENU) &&
                 (altDown || ctrlDown || shiftDown)) ||
                (isKeyDown && kb->vkCode == VK_SPACE && winDown);

            if (layoutCombo) {
                self->m_typingStartCueArmed.store(true);
                PostMessageW(self->m_notifyHwnd, ftg::WM_APP_OS_LANG_SWITCH, 0, 0);
            } else if (isKeyDown && !ctrlDown && !altDown && !winDown && IsPrintableTypingKey(kb->vkCode)) {
                const ULONGLONG now = GetTickCount64();
                const ULONGLONG prev = self->m_lastKeyTick.exchange(now);
                if (now - prev >= self->m_typingIdleThresholdMs.load()) {
                    self->m_typingStartCueArmed.store(true);
                }
                if (self->m_typingStartCueArmed.exchange(false)) {
                    PostMessageW(self->m_notifyHwnd, ftg::WM_APP_KEY_ACTIVITY, 0, 0);
                }
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

LRESULT CALLBACK EventMonitor::LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    auto* self = s_instance;
    if (nCode == HC_ACTION && self && self->m_notifyHwnd) {
        // Fast path: ignore mouse move completely
        if (wParam == WM_LBUTTONDOWN || wParam == WM_RBUTTONDOWN || wParam == WM_MBUTTONDOWN) {
            if (self->m_rctrlPending) {
                self->m_rctrlDirty = true;
            }

            const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
            const bool paletteVisible = self->m_paletteVisible.load();
            const bool insidePalette = paletteVisible && PtInRect(&self->m_paletteRect, ms->pt);

            if (wParam == WM_LBUTTONDOWN && !insidePalette) {
                self->m_lastClickX.store(ms->pt.x);
                self->m_lastClickY.store(ms->pt.y);
                self->m_lastClickTick.store(GetTickCount64());
                self->m_typingStartCueArmed.store(true);
            }

            if (paletteVisible && !insidePalette) {
                if (!self->m_palettePinned.load()) {
                    PostMessageW(self->m_notifyHwnd, WM_APP_DISMISS_PALETTE, 0, 0);
                } else {
                    // When pinned and user clicks outside to type in target app, yield keyboard capture
                    // while keeping the pinned palette visible; clicking inside palette re-arms it.
                    self->m_paletteKbdNavActive.store(false);
                }
            } else if (paletteVisible && insidePalette) {
                self->m_paletteKbdNavActive.store(true);
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

} // namespace ftg::input
