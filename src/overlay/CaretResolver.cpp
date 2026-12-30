#include "overlay/CaretResolver.h"
#include <oleacc.h>
#include <uiautomation.h>
#include <algorithm>
#include <cmath>
#include <cwchar>

namespace ftg::overlay {

namespace {

UINT GetDpiForWindowSafe(HWND hwnd) {
    if (hwnd) {
        const UINT dpi = GetDpiForWindow(hwnd);
        if (dpi > 0) return dpi;
    }
    return 96;
}

bool IsChromiumOrElectronWindow(HWND hwnd) {
    if (!hwnd) return false;
    wchar_t cls[128]{};
    if (GetClassNameW(hwnd, cls, 128) > 0) {
        if (wcsncmp(cls, L"Chrome_WidgetWin_", 17) == 0 ||
            wcscmp(cls, L"Chrome_RenderWidgetHostHWND") == 0) {
            return true;
        }
    }
    HWND root = GetAncestor(hwnd, GA_ROOT);
    if (root && root != hwnd && GetClassNameW(root, cls, 128) > 0) {
        return wcsncmp(cls, L"Chrome_WidgetWin_", 17) == 0;
    }
    return false;
}

void LightWakeChromiumAccessibility(HWND hwnd) {
    if (!hwnd) return;
    DWORD_PTR res = 0;
    // Strict non-blocking 10ms timeout so hung/busy tabs never stall the UIA worker
    SendMessageTimeoutW(hwnd, WM_GETOBJECT, 0, static_cast<LPARAM>(OBJID_CLIENT),
                        SMTO_ABORTIFHUNG | SMTO_BLOCK, 10, &res);
}

bool ExtractBoundingRectFromSafeArray(SAFEARRAY* psa, RECT& outRect) {
    if (!psa) return false;
    LONG lBound = 0;
    LONG uBound = -1;
    if (FAILED(SafeArrayGetLBound(psa, 1, &lBound)) || FAILED(SafeArrayGetUBound(psa, 1, &uBound))) {
        return false;
    }
    if (uBound - lBound + 1 < 4) return false;

    double vals[4]{};
    for (LONG i = 0; i < 4; ++i) {
        LONG idx = lBound + i;
        if (FAILED(SafeArrayGetElement(psa, &idx, &vals[i]))) return false;
    }
    if (vals[2] < 0.0 || vals[3] <= 0.0) return false;

    outRect.left = static_cast<LONG>(std::lround(vals[0]));
    outRect.top = static_cast<LONG>(std::lround(vals[1]));
    outRect.right = static_cast<LONG>(std::lround(vals[0] + std::max(1.0, vals[2])));
    outRect.bottom = static_cast<LONG>(std::lround(vals[1] + vals[3]));
    return true;
}

bool QueryUiaCaret(IUIAutomation* uia, CaretPosition& out) {
    if (!uia) return false;
    IUIAutomationElement* focused = nullptr;
    if (FAILED(uia->GetFocusedElement(&focused)) || !focused) {
        return false;
    }

    bool ok = false;

    // 1. Prefer TextPattern2::GetCaretRange
    IUIAutomationTextPattern2* tp2 = nullptr;
    if (SUCCEEDED(focused->GetCurrentPatternAs(UIA_TextPattern2Id, IID_PPV_ARGS(&tp2))) && tp2) {
        BOOL isActive = FALSE;
        IUIAutomationTextRange* range = nullptr;
        if (SUCCEEDED(tp2->GetCaretRange(&isActive, &range)) && range) {
            SAFEARRAY* psa = nullptr;
            if (SUCCEEDED(range->GetBoundingRectangles(&psa)) && psa) {
                ok = ExtractBoundingRectFromSafeArray(psa, out.rect);
                SafeArrayDestroy(psa);
            }
            if (!ok) {
                range->ExpandToEnclosingUnit(TextUnit_Character);
                SAFEARRAY* psaExp = nullptr;
                if (SUCCEEDED(range->GetBoundingRectangles(&psaExp)) && psaExp) {
                    ok = ExtractBoundingRectFromSafeArray(psaExp, out.rect);
                    SafeArrayDestroy(psaExp);
                }
            }
            range->Release();
        }
        tp2->Release();
    }

    // 2. Fallback to TextPattern::GetSelection -> ExpandToEnclosingUnit(TextUnit_Character)
    if (!ok) {
        IUIAutomationTextPattern* tp = nullptr;
        if (SUCCEEDED(focused->GetCurrentPatternAs(UIA_TextPatternId, IID_PPV_ARGS(&tp))) && tp) {
            IUIAutomationTextRangeArray* sel = nullptr;
            if (SUCCEEDED(tp->GetSelection(&sel)) && sel) {
                int len = 0;
                sel->get_Length(&len);
                if (len > 0) {
                    IUIAutomationTextRange* range = nullptr;
                    if (SUCCEEDED(sel->GetElement(0, &range)) && range) {
                        SAFEARRAY* psa = nullptr;
                        if (SUCCEEDED(range->GetBoundingRectangles(&psa)) && psa) {
                            ok = ExtractBoundingRectFromSafeArray(psa, out.rect);
                            SafeArrayDestroy(psa);
                        }
                        if (!ok) {
                            range->ExpandToEnclosingUnit(TextUnit_Character);
                            SAFEARRAY* psaExp = nullptr;
                            if (SUCCEEDED(range->GetBoundingRectangles(&psaExp)) && psaExp) {
                                ok = ExtractBoundingRectFromSafeArray(psaExp, out.rect);
                                SafeArrayDestroy(psaExp);
                            }
                        }
                        range->Release();
                    }
                }
                sel->Release();
            }
            tp->Release();
        }
    }

    focused->Release();
    if (ok) {
        out.source = CaretSource::UIAutomation;
        out.valid = true;
    }
    return ok;
}

} // namespace

CaretResolver::~CaretResolver() {
    Shutdown();
}

void CaretResolver::Initialize() {
    if (m_uiaThread.joinable()) return;
    m_stopping.store(false);
    m_reqEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    m_doneEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    m_uiaThread = std::thread(&CaretResolver::UiaWorkerMain, this);
}

void CaretResolver::Shutdown() {
    m_stopping.store(true);
    if (m_reqEvent) SetEvent(m_reqEvent);
    if (m_uiaThread.joinable()) {
        m_uiaThread.join();
    }
    if (m_reqEvent) {
        CloseHandle(m_reqEvent);
        m_reqEvent = nullptr;
    }
    if (m_doneEvent) {
        CloseHandle(m_doneEvent);
        m_doneEvent = nullptr;
    }
}

void CaretResolver::UiaWorkerMain() {
    const HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IUIAutomation* uia = nullptr;

    while (!m_stopping.load()) {
        WaitForSingleObject(m_reqEvent, INFINITE);
        if (m_stopping.load()) break;

        if (!uia) {
            CoCreateInstance(CLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&uia));
        }

        uint64_t seq = 0;
        HWND hwnd = nullptr;
        {
            std::lock_guard lock(m_reqMutex);
            seq = m_reqSeq;
            hwnd = m_reqHwnd;
        }

        CaretPosition pos{};
        pos.dpi = GetDpiForWindowSafe(hwnd);
        if (!QueryUiaCaret(uia, pos) && IsChromiumOrElectronWindow(hwnd)) {
            LightWakeChromiumAccessibility(hwnd);
            QueryUiaCaret(uia, pos);
        }

        {
            std::lock_guard lock(m_resMutex);
            m_resPos = pos;
            m_resSeq = seq;
        }
        SetEvent(m_doneEvent);
    }

    if (uia) uia->Release();
    if (SUCCEEDED(hrCo)) CoUninitialize();
}

bool CaretResolver::TryGuiThreadInfo(DWORD tid, CaretPosition& out) {
    GUITHREADINFO gti{};
    gti.cbSize = sizeof(gti);
    if (!GetGUIThreadInfo(tid, &gti)) return false;
    if (!gti.hwndCaret || IsRectEmpty(&gti.rcCaret)) return false;

    RECT rc = gti.rcCaret;
    MapWindowPoints(gti.hwndCaret, nullptr, reinterpret_cast<POINT*>(&rc), 2);
    if (rc.right <= rc.left) rc.right = rc.left + 1;
    if (rc.bottom <= rc.top) return false;

    out.rect = rc;
    out.dpi = GetDpiForWindowSafe(gti.hwndCaret);
    out.source = CaretSource::GuiThreadInfo;
    out.valid = true;
    return true;
}

bool CaretResolver::TryUiaWithTimeout(HWND focusHwnd, DWORD timeoutMs, CaretPosition& out) {
    if (!m_reqEvent || !m_doneEvent) return false;

    // Enforce strict < 25 ms non-blocking budget
    const DWORD cappedTimeout = std::min<DWORD>(timeoutMs, 24);

    uint64_t seq = 0;
    {
        std::lock_guard lock(m_reqMutex);
        seq = ++m_reqSeq;
        m_reqHwnd = focusHwnd;
    }
    ResetEvent(m_doneEvent);
    SetEvent(m_reqEvent);

    if (WaitForSingleObject(m_doneEvent, cappedTimeout) == WAIT_OBJECT_0) {
        std::lock_guard lock(m_resMutex);
        if (m_resSeq == seq && m_resPos.valid) {
            out = m_resPos;
            return true;
        }
    }
    return false;
}

bool CaretResolver::TryMsaa(HWND focusHwnd, CaretPosition& out) {
    if (!focusHwnd) return false;
    IAccessible* acc = nullptr;
    if (FAILED(AccessibleObjectFromWindow(
            focusHwnd, static_cast<DWORD>(OBJID_CARET), IID_IAccessible, reinterpret_cast<void**>(&acc))) || !acc) {
        return false;
    }

    VARIANT varSelf{};
    varSelf.vt = VT_I4;
    varSelf.lVal = CHILDID_SELF;
    long x = 0, y = 0, w = 0, h = 0;
    const HRESULT hr = acc->accLocation(&x, &y, &w, &h, varSelf);
    acc->Release();

    if (SUCCEEDED(hr) && h > 0 && (x != 0 || y != 0)) {
        out.rect = RECT{x, y, x + std::max(1L, w), y + h};
        out.dpi = GetDpiForWindowSafe(focusHwnd);
        out.source = CaretSource::Msaa;
        out.valid = true;
        return true;
    }
    return false;
}

bool CaretResolver::TryLastClickAnchor(HWND focusHwnd, const POINT* lastClickAnchor, CaretPosition& out) {
    if (!lastClickAnchor) return false;

    HWND checkHwnd = focusHwnd ? GetAncestor(focusHwnd, GA_ROOT) : GetForegroundWindow();
    if (!checkHwnd) checkHwnd = focusHwnd;
    if (checkHwnd) {
        RECT winRc{};
        if (GetWindowRect(checkHwnd, &winRc) && !PtInRect(&winRc, *lastClickAnchor)) {
            return false;
        }
    }

    out.rect = RECT{lastClickAnchor->x, lastClickAnchor->y, lastClickAnchor->x + 1, lastClickAnchor->y + 18};
    out.dpi = GetDpiForWindowSafe(focusHwnd);
    out.source = CaretSource::LastClickAnchor;
    out.valid = true;
    return true;
}

CaretPosition CaretResolver::Resolve(
    HWND focusHwnd,
    DWORD focusThreadId,
    const POINT* lastClickAnchor,
    DWORD uiaTimeoutMs) {
    CaretPosition pos{};

    // Tier 1: GetGUIThreadInfo
    if (TryGuiThreadInfo(focusThreadId, pos)) {
        return pos;
    }

    // Tier 2: UI Automation (dedicated STA thread + < 25ms timeout + Chromium/Electron wake)
    if (TryUiaWithTimeout(focusHwnd, uiaTimeoutMs, pos)) {
        return pos;
    }

    // Tier 3: MSAA OBJID_CARET
    if (TryMsaa(focusHwnd, pos)) {
        return pos;
    }

    // Tier 4a: Last left-click anchor inside active window
    if (TryLastClickAnchor(focusHwnd, lastClickAnchor, pos)) {
        return pos;
    }

    // Tier 4b: Current mouse cursor fallback
    POINT pt{};
    GetCursorPos(&pt);
    pos.rect = RECT{pt.x, pt.y, pt.x + 1, pt.y + 18};
    pos.dpi = GetDpiForWindowSafe(focusHwnd);
    pos.source = CaretSource::CursorFallback;
    pos.valid = true;
    return pos;
}

POINT CaretResolver::ComputeClampedPopupOrigin(
    const CaretPosition& caret,
    int widthPx,
    int heightPx,
    int yOffsetPx) {
    POINT anchor{caret.rect.left, caret.rect.bottom + yOffsetPx};
    if (caret.source == CaretSource::CursorFallback || caret.source == CaretSource::LastClickAnchor) {
        anchor.x = caret.rect.left + 12;
        anchor.y = caret.rect.top + 16;
    }

    HMONITOR mon = MonitorFromPoint(anchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(mon, &mi);
    const RECT work = mi.rcWork;

    int x = anchor.x;
    int y = anchor.y;

    // Flip above caret if overflowing bottom of work area
    if (y + heightPx > work.bottom - 6) {
        const int aboveY = caret.rect.top - heightPx - yOffsetPx;
        if (aboveY >= work.top + 6) {
            y = aboveY;
        } else {
            y = work.bottom - heightPx - 6;
        }
    }
    if (y < work.top + 6) y = work.top + 6;

    if (x + widthPx > work.right - 6) {
        x = work.right - widthPx - 6;
    }
    if (x < work.left + 6) x = work.left + 6;

    return POINT{x, y};
}

} // namespace ftg::overlay
