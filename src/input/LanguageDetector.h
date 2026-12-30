#pragma once

#include "core/Types.h"
#include <unordered_map>

namespace ftg::input {

class LanguageDetector {
public:
    /// Detects the active input language and Persian layout variant for the foreground focus window
    /// (including UWP ApplicationFrameHost.exe -> Windows.UI.Core.CoreWindow).
    [[nodiscard]] DetectedLanguage DetectActive();

    /// Classifies a Persian HKL as Standard (KBDFAR.DLL / 00050429) or Legacy (KBDFA.DLL / 00000429).
    [[nodiscard]] PersianLayoutVariant ClassifyPersianHkl(HKL hkl);

    /// Finds installed English and Persian HKLs on the system.
    void FindInstalledHkls(HKL& outEn, HKL& outFa, PersianLayoutVariant preferredVariant = PersianLayoutVariant::Unknown);

    /// Requests the target foreground window/thread to switch to targetHkl.
    static void SwitchWindowLayout(HWND targetHwnd, HKL targetHkl);

private:
    static HWND ResolveRealFocusWindow(HWND candidateHwnd);
    static std::wstring QueryIso639Code(LANGID langId);
    static PersianLayoutVariant ProbeVariantFromRegistryOrToUnicode(HKL hkl);

    std::unordered_map<HKL, PersianLayoutVariant> m_variantCache;
};

} // namespace ftg::input
