#include "input/LanguageDetector.h"
#include "core/StringUtils.h"
#include <cwchar>
#include <vector>

namespace ftg::input {

namespace {

struct CoreWindowSearch {
    HWND found = nullptr;
};

BOOL CALLBACK EnumChildFindCoreWindow(HWND hwnd, LPARAM lParam) {
    wchar_t cls[128]{};
    if (GetClassNameW(hwnd, cls, 128) > 0) {
        if (wcscmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
            auto* ctx = reinterpret_cast<CoreWindowSearch*>(lParam);
            ctx->found = hwnd;
            return FALSE;
        }
    }
    return TRUE;
}

bool IsApplicationFrameHost(HWND hwnd) {
    if (!hwnd) return false;
    wchar_t cls[128]{};
    if (GetClassNameW(hwnd, cls, 128) > 0 && wcscmp(cls, L"ApplicationFrameWindow") == 0) {
        return true;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return false;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return false;
    wchar_t exePath[MAX_PATH]{};
    DWORD len = MAX_PATH;
    bool isFrameHost = false;
    if (QueryFullProcessImageNameW(proc, 0, exePath, &len)) {
        const std::wstring_view path(exePath, len);
        constexpr std::wstring_view kSuffix = L"ApplicationFrameHost.exe";
        if (path.size() >= kSuffix.size()) {
            const auto tail = ftg::core::ToLowerAscii(path.substr(path.size() - kSuffix.size()));
            isFrameHost = (tail == L"applicationframehost.exe");
        }
    }
    CloseHandle(proc);
    return isFrameHost;
}

} // namespace

HWND LanguageDetector::ResolveRealFocusWindow(HWND candidateHwnd) {
    if (!candidateHwnd) return nullptr;
    if (IsApplicationFrameHost(candidateHwnd)) {
        CoreWindowSearch search{};
        EnumChildWindows(candidateHwnd, EnumChildFindCoreWindow, reinterpret_cast<LPARAM>(&search));
        if (search.found) {
            return search.found;
        }
    }
    return candidateHwnd;
}

std::wstring LanguageDetector::QueryIso639Code(LANGID langId) {
    wchar_t iso[16]{};
    const LCID lcid = MAKELCID(langId, SORT_DEFAULT);
    if (GetLocaleInfoW(lcid, LOCALE_SISO639LANGNAME, iso, 16) > 0) {
        std::wstring code = ftg::core::ToUpperAscii(iso);
        if (code.size() > 2) code.resize(2);
        return code;
    }
    return L"??";
}

PersianLayoutVariant LanguageDetector::ProbeVariantFromRegistryOrToUnicode(HKL hkl) {
    if (!hkl) return PersianLayoutVariant::Unknown;

    const WORD hi = HIWORD(reinterpret_cast<UINT_PTR>(hkl));

    // 1. Registry check when extended Layout ID is present (0xF0xx)
    if ((hi & 0xF000) == 0xF000) {
        wchar_t targetId[8]{};
        swprintf_s(targetId, L"%04X", static_cast<unsigned>(hi & 0x0FFF));

        HKEY rootKey = nullptr;
        if (RegOpenKeyExW(
                HKEY_LOCAL_MACHINE,
                L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts",
                0,
                KEY_READ,
                &rootKey) == ERROR_SUCCESS) {
            wchar_t subName[32]{};
            DWORD idx = 0;
            DWORD subLen = 32;
            while (RegEnumKeyExW(rootKey, idx++, subName, &subLen, nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS) {
                if (wcslen(subName) == 8 && _wcsicmp(subName + 4, L"0429") == 0) {
                    HKEY subKey = nullptr;
                    if (RegOpenKeyExW(rootKey, subName, 0, KEY_READ, &subKey) == ERROR_SUCCESS) {
                        wchar_t layoutId[16]{};
                        DWORD cb = sizeof(layoutId);
                        if (RegQueryValueExW(subKey, L"Layout Id", nullptr, nullptr,
                                             reinterpret_cast<LPBYTE>(layoutId), &cb) == ERROR_SUCCESS) {
                            if (_wcsicmp(layoutId, targetId) == 0) {
                                wchar_t layoutFile[64]{};
                                DWORD cbFile = sizeof(layoutFile);
                                if (RegQueryValueExW(subKey, L"Layout File", nullptr, nullptr,
                                                     reinterpret_cast<LPBYTE>(layoutFile), &cbFile) == ERROR_SUCCESS) {
                                    RegCloseKey(subKey);
                                    RegCloseKey(rootKey);
                                    if (_wcsicmp(layoutFile, L"KBDFAR.DLL") == 0) return PersianLayoutVariant::Standard;
                                    if (_wcsicmp(layoutFile, L"KBDFA.DLL") == 0) return PersianLayoutVariant::Legacy;
                                }
                            }
                        }
                        RegCloseKey(subKey);
                    }
                }
                subLen = 32;
            }
            RegCloseKey(rootKey);
        }
    }

    // 2. Deterministic ToUnicodeEx probe (handles 0x0429 base layout and custom layouts)
    BYTE shiftState[256]{};
    shiftState[VK_SHIFT] = 0x80;
    wchar_t buf[16]{};
    const UINT scR = MapVirtualKeyExW('R', MAPVK_VK_TO_VSC, hkl);
    const int rcR = ToUnicodeEx('R', scR, shiftState, buf, 16, 0x4, hkl);
    if (rcR > 1 && std::wstring_view(buf, static_cast<size_t>(rcR)) == L"\u0631\u064A\u0627\u0644") {
        return PersianLayoutVariant::Legacy;
    }

    BYTE noShift[256]{};
    const UINT scM = MapVirtualKeyExW('M', MAPVK_VK_TO_VSC, hkl);
    const int rcM = ToUnicodeEx('M', scM, noShift, buf, 16, 0x4, hkl);
    if (rcM == 1) {
        if (buf[0] == L'\u067E') return PersianLayoutVariant::Standard; // پ on M
        if (buf[0] == L'\u0626') return PersianLayoutVariant::Legacy;   // ئ on M
    }

    if (hi == 0x0429 || hi == 0x0000) {
        return PersianLayoutVariant::Legacy;
    }
    return PersianLayoutVariant::Standard;
}

PersianLayoutVariant LanguageDetector::ClassifyPersianHkl(HKL hkl) {
    if (!hkl) return PersianLayoutVariant::Unknown;
    const auto it = m_variantCache.find(hkl);
    if (it != m_variantCache.end()) {
        return it->second;
    }
    const PersianLayoutVariant variant = ProbeVariantFromRegistryOrToUnicode(hkl);
    m_variantCache.emplace(hkl, variant);
    return variant;
}

DetectedLanguage LanguageDetector::DetectActive() {
    DetectedLanguage result;

    GUITHREADINFO gti{};
    gti.cbSize = sizeof(gti);
    HWND hwnd = nullptr;
    if (GetGUIThreadInfo(0, &gti)) {
        hwnd = gti.hwndFocus ? gti.hwndFocus : gti.hwndActive;
    }
    if (!hwnd) {
        hwnd = GetForegroundWindow();
    }

    HWND realHwnd = ResolveRealFocusWindow(hwnd);
    if (!realHwnd) {
        realHwnd = GetForegroundWindow();
    }

    DWORD tid = 0;
    if (realHwnd) {
        tid = GetWindowThreadProcessId(realHwnd, nullptr);
    }
    if (!tid) {
        tid = GetCurrentThreadId();
    }

    HKL hkl = GetKeyboardLayout(tid);
    if (!hkl) {
        hkl = GetKeyboardLayout(0);
    }

    result.hkl = hkl;
    result.focusHwnd = realHwnd;
    result.focusThreadId = tid;

    const LANGID langId = LOWORD(reinterpret_cast<UINT_PTR>(hkl));
    const WORD primary = langId & 0x3FF;

    if (primary == 0x29) {
        result.category = LangCategory::Persian;
        result.persianVariant = ClassifyPersianHkl(hkl);
        result.shortCode = L"FA";
        result.badgeText = L"\u0641\u0627"; // فا
    } else if (primary == 0x09) {
        result.category = LangCategory::English;
        result.shortCode = L"EN";
        result.badgeText = L"EN";
    } else {
        result.category = LangCategory::Other;
        result.shortCode = QueryIso639Code(langId);
        result.badgeText = result.shortCode;
    }

    return result;
}

void LanguageDetector::FindInstalledHkls(HKL& outEn, HKL& outFa, PersianLayoutVariant preferredVariant) {
    outEn = nullptr;
    outFa = nullptr;
    const int count = GetKeyboardLayoutList(0, nullptr);
    if (count <= 0) return;

    std::vector<HKL> hkls(static_cast<size_t>(count));
    GetKeyboardLayoutList(count, hkls.data());

    for (HKL hkl : hkls) {
        const WORD primary = LOWORD(reinterpret_cast<UINT_PTR>(hkl)) & 0x3FF;
        if (primary == 0x09 && !outEn) {
            outEn = hkl;
        } else if (primary == 0x29) {
            if (!outFa) {
                outFa = hkl;
            } else if (preferredVariant != PersianLayoutVariant::Unknown &&
                       ClassifyPersianHkl(hkl) == preferredVariant) {
                outFa = hkl;
            }
        }
    }
}

void LanguageDetector::SwitchWindowLayout(HWND targetHwnd, HKL targetHkl) {
    if (!targetHkl) return;
    HWND dst = targetHwnd ? targetHwnd : GetForegroundWindow();
    if (!dst) return;
    PostMessageW(dst, WM_INPUTLANGCHANGEREQUEST, 0, reinterpret_cast<LPARAM>(targetHkl));
}

} // namespace ftg::input
