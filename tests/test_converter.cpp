#include "convert/LayoutConverter.h"
#include "core/ConfigManager.h"
#include "core/StringUtils.h"
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {

int g_failures = 0;

void ExpectEq(const std::wstring& actual, const std::wstring& expected, const char* testName) {
    if (actual != expected) {
        ++g_failures;
        std::cerr << "[FAIL] " << testName << "\n"
                  << "  Expected: " << ftg::core::WideToUtf8(expected) << "\n"
                  << "  Actual:   " << ftg::core::WideToUtf8(actual) << "\n";
    }
}

void ExpectTrue(bool cond, const char* testName) {
    if (!cond) {
        ++g_failures;
        std::cerr << "[FAIL] " << testName << "\n";
    }
}

void TestBasicConversions() {
    ftg::convert::LayoutConverter stdConv(ftg::PersianLayoutVariant::Standard);
    ftg::convert::LayoutConverter legConv(ftg::PersianLayoutVariant::Legacy);

    // Basic words EN -> FA
    ExpectEq(stdConv.ConvertEnToFa(L"sghl"), L"\u0633\u0644\u0627\u0645", "Standard EN->FA sghl -> سلام");
    ExpectEq(legConv.ConvertEnToFa(L"sghl"), L"\u0633\u0644\u0627\u0645", "Legacy EN->FA sghl -> سلام");

    // Basic words FA -> EN
    ExpectEq(stdConv.ConvertFaToEn(L"\u0627\u062B\u0645\u0645\u062E"), L"hello", "Standard FA->EN اثممخ -> hello");
    ExpectEq(legConv.ConvertFaToEn(L"\u0627\u062B\u0645\u0645\u062E"), L"hello", "Legacy FA->EN اثممخ -> hello");

    // Auto direction detection
    const auto autoFa = stdConv.ConvertAuto(L"\u0627\u062B\u0645\u0645\u062E");
    ExpectTrue(autoFa.appliedDirection == ftg::convert::ConvertDirection::FaToEn, "Auto direction FA->EN");
    ExpectEq(autoFa.text, L"hello", "Auto ConvertAuto اثممخ -> hello");

    const auto autoEn = stdConv.ConvertAuto(L"sghl");
    ExpectTrue(autoEn.appliedDirection == ftg::convert::ConvertDirection::EnToFa, "Auto direction EN->FA");
    ExpectEq(autoEn.text, L"\u0633\u0644\u0627\u0645", "Auto ConvertAuto sghl -> سلام");
}

void TestShiftedPunctuationAndMixedDigits() {
    ftg::convert::LayoutConverter stdConv(ftg::PersianLayoutVariant::Standard);
    ftg::convert::LayoutConverter legConv(ftg::PersianLayoutVariant::Legacy);

    // Standard: m -> پ, Shift+H -> آ, Shift+C -> ژ, Shift+? -> ؟, digits -> ۱۲۳
    ExpectEq(stdConv.ConvertEnToFa(L"m"), L"\u067E", "Standard m -> پ");
    ExpectEq(stdConv.ConvertEnToFa(L"HC?"), L"\u0622\u0698\u061F", "Standard shifted HC? -> آژ؟");
    ExpectEq(stdConv.ConvertEnToFa(L"123"), L"\u06F1\u06F2\u06F3", "Standard digits 123 -> ۱۲۳");
    ExpectEq(stdConv.ConvertFaToEn(L"\u06F1\u06F2\u06F3\u0633\u0644\u0627\u0645"), L"123sghl", "Standard mixed digits ۱۲۳سلام -> 123sghl");
    ExpectEq(stdConv.ConvertEnToFa(L"a&b?"), L"\u0634\u060C\u0630\u061F", "Standard punctuation a&b? -> ش،ذ؟");

    // Legacy: \ -> پ, m -> ئ, Shift+H -> آ, Shift+C -> ژ, Shift+T -> ،, Shift+K -> «, Shift+L -> »
    ExpectEq(legConv.ConvertEnToFa(L"\\"), L"\u067E", "Legacy \\ -> پ");
    ExpectEq(legConv.ConvertEnToFa(L"m"), L"\u0626", "Legacy m -> ئ");
    ExpectEq(legConv.ConvertEnToFa(L"HC?"), L"\u0622\u0698\u061F", "Legacy shifted HC? -> آژ؟");
    ExpectEq(legConv.ConvertEnToFa(L"KT L"), L"\u00AB\u060C \u00BB", "Legacy shifted punctuation KTL -> «، »");
    ExpectEq(legConv.ConvertFaToEn(L"\u06F4\u06F5\u0633\u0644\u0627\u0645"), L"45sghl", "Legacy mixed Persian digits ۴۵سلام -> 45sghl");
}

void TestLegacyShiftRRialLigatures() {
    // 1. Default Legacy (convertNormalizedRialToR = true)
    ftg::convert::LayoutConverter legNormOn(ftg::PersianLayoutVariant::Legacy, true);

    // 4-char Arabic-Yeh Rial ligature: ريالثشزف -> React (NOT vXhgeact)
    ExpectEq(
        legNormOn.ConvertFaToEn(L"\u0631\u064A\u0627\u0644\u062B\u0634\u0632\u0641"),
        L"React",
        "Legacy FA->EN ريالثشزف -> React");

    // 4-char Arabic-Yeh Rial ligature: ريالعد -> Run
    ExpectEq(
        legNormOn.ConvertFaToEn(L"\u0631\u064A\u0627\u0644\u0639\u062F"),
        L"Run",
        "Legacy FA->EN ريالعد -> Run");

    // Single Rial Sign U+FDFC: ﷼ثشزف -> React
    ExpectEq(
        legNormOn.ConvertFaToEn(L"\uFDFC\u062B\u0634\u0632\u0641"),
        L"React",
        "Legacy FA->EN ﷼ثشزف -> React");

    // Normalized Persian-Yeh variant: ریالثشزف -> React when enabled
    ExpectEq(
        legNormOn.ConvertFaToEn(L"\u0631\u06CC\u0627\u0644\u062B\u0634\u0632\u0641"),
        L"React",
        "Legacy FA->EN normalized ریالثشزف -> React (enabled)");

    // 2. Normalized Rial disabled (convertNormalizedRialToR = false)
    ftg::convert::LayoutConverter legNormOff(ftg::PersianLayoutVariant::Legacy, false);

    // Arabic-Yeh ligature must STILL map to R
    ExpectEq(
        legNormOff.ConvertFaToEn(L"\u0631\u064A\u0627\u0644\u062B\u0634\u0632\u0641"),
        L"React",
        "Legacy FA->EN ريالثشزف -> React even when normalized option disabled");

    // Normalized Persian-Yeh variant falls back to single-char mapping -> vdhgeact
    ExpectEq(
        legNormOff.ConvertFaToEn(L"\u0631\u06CC\u0627\u0644\u062B\u0634\u0632\u0641"),
        L"vdhgeact",
        "Legacy FA->EN normalized ریالثشزف -> vdhgeact (disabled)");

    // 3. Reverse EN -> FA for "React" on Legacy vs Standard
    ExpectEq(
        legNormOn.ConvertEnToFa(L"React"),
        L"\u0631\u064A\u0627\u0644\u062B\u0634\u0632\u0641",
        "Legacy EN->FA React -> ريالثشزف");

    ftg::convert::LayoutConverter stdConv(ftg::PersianLayoutVariant::Standard);
    ExpectEq(
        stdConv.ConvertEnToFa(L"React"),
        L"\u064B\u062B\u0634\u0632\u0641",
        "Standard EN->FA React -> ًثشزف");
}

void TestRuntimeToUnicodeExIntrospectionIfInstalled() {
    // Probe Windows keyboard layouts if 00000409 and 00000429/00050429 exist on host
    const int count = GetKeyboardLayoutList(0, nullptr);
    if (count <= 0) return;
    std::vector<HKL> hkls(static_cast<size_t>(count));
    GetKeyboardLayoutList(count, hkls.data());

    HKL enHkl = nullptr;
    HKL faHkl = nullptr;
    for (HKL h : hkls) {
        const WORD primary = LOWORD(reinterpret_cast<UINT_PTR>(h)) & 0x3FF;
        if (primary == 0x09 && !enHkl) enHkl = h;
        if (primary == 0x29 && !faHkl) faHkl = h;
    }
    if (enHkl && faHkl) {
        ftg::convert::LayoutConverter dyn;
        dyn.ConfigureDynamic(enHkl, faHkl, ftg::PersianLayoutVariant::Unknown, true);
        ExpectEq(dyn.ConvertEnToFa(L"sghl"), L"\u0633\u0644\u0627\u0645", "Dynamic HKL sghl -> سلام");
        ExpectEq(dyn.ConvertFaToEn(L"\u0627\u062B\u0645\u0645\u062E"), L"hello", "Dynamic HKL اثممخ -> hello");
    }
}

void TestConfigJsonRoundTrip() {
    ftg::AppConfig defaults;
    ExpectTrue(defaults.audioOnTypingStart, "Config defaults audioOnTypingStart == true");
    ExpectTrue(!defaults.audioOnFocusChange, "Config defaults audioOnFocusChange == false");
    ExpectTrue(!defaults.audioOnLanguageSwitch, "Config defaults audioOnLanguageSwitch == false");
    ExpectTrue(defaults.typingIdleThresholdMs == 5000, "Config defaults typingIdleThresholdMs == 5000");
    ExpectTrue(std::abs(defaults.audioVolume - 0.25) < 1e-6, "Config defaults audioVolume == 0.25");
    ExpectTrue(defaults.capsLockSwitchEnabled, "Config defaults capsLockSwitchEnabled == true");
    ExpectTrue(defaults.rightCtrlTapPalette, "Config defaults rightCtrlTapPalette == true");
    ExpectTrue(defaults.altCapsPalette, "Config defaults altCapsPalette == true");
    ExpectTrue(defaults.ctrlCapsConvert, "Config defaults ctrlCapsConvert == true");
    ExpectTrue(!defaults.hasSeenHelp, "Config defaults hasSeenHelp == false");

    ftg::AppConfig cfg;
    cfg.paletteHotkey = L"Win+Alt+Z";
    cfg.convertHotkey = L"Ctrl+Shift+F12";
    cfg.caretIndicatorEnabled = false;
    cfg.audioOnTypingStart = false;
    cfg.audioOnFocusChange = true;
    cfg.audioOnLanguageSwitch = true;
    cfg.typingIdleThresholdMs = 8500;
    cfg.audioVolume = 0.42;
    cfg.capsLockSwitchEnabled = false;
    cfg.ctrlCapsConvert = false;
    cfg.altCapsPalette = false;
    cfg.rightCtrlTapPalette = false;
    cfg.hasSeenHelp = true;
    cfg.layoutMode = ftg::LayoutModeSetting::Legacy;
    cfg.convertNormalizedRialToR = false;

    const std::string json = ftg::core::ConfigManager::ToJson(cfg);
    ftg::AppConfig parsed;
    ExpectTrue(ftg::core::ConfigManager::FromJson(json, parsed), "ConfigManager FromJson");
    ExpectEq(parsed.paletteHotkey, L"Win+Alt+Z", "Config roundtrip paletteHotkey");
    ExpectEq(parsed.convertHotkey, L"Ctrl+Shift+F12", "Config roundtrip convertHotkey");
    ExpectTrue(!parsed.caretIndicatorEnabled, "Config roundtrip caretIndicatorEnabled");
    ExpectTrue(!parsed.audioOnTypingStart, "Config roundtrip audioOnTypingStart");
    ExpectTrue(parsed.audioOnFocusChange, "Config roundtrip audioOnFocusChange");
    ExpectTrue(parsed.audioOnLanguageSwitch, "Config roundtrip audioOnLanguageSwitch");
    ExpectTrue(parsed.typingIdleThresholdMs == 8500, "Config roundtrip typingIdleThresholdMs");
    ExpectTrue(std::abs(parsed.audioVolume - 0.42) < 1e-4, "Config roundtrip audioVolume");
    ExpectTrue(!parsed.capsLockSwitchEnabled, "Config roundtrip capsLockSwitchEnabled");
    ExpectTrue(!parsed.ctrlCapsConvert, "Config roundtrip ctrlCapsConvert");
    ExpectTrue(!parsed.altCapsPalette, "Config roundtrip altCapsPalette");
    ExpectTrue(!parsed.rightCtrlTapPalette, "Config roundtrip rightCtrlTapPalette");
    ExpectTrue(parsed.hasSeenHelp, "Config roundtrip hasSeenHelp");
    ExpectTrue(parsed.layoutMode == ftg::LayoutModeSetting::Legacy, "Config roundtrip layoutMode");
    ExpectTrue(!parsed.convertNormalizedRialToR, "Config roundtrip convertNormalizedRialToR");

    // Backwards-compatibility migration from legacy config keys
    const char* legacyJson = R"({
        "audioCueEnabled": false,
        "audioCueVolumePercent": 40,
        "idleTriggerSeconds": 7
    })";
    ftg::AppConfig migrated;
    ExpectTrue(ftg::core::ConfigManager::FromJson(legacyJson, migrated), "ConfigManager FromJson legacy");
    ExpectTrue(!migrated.audioOnTypingStart, "Legacy migration audioCueEnabled -> audioOnTypingStart");
    ExpectTrue(std::abs(migrated.audioVolume - 0.40) < 1e-4, "Legacy migration audioCueVolumePercent -> audioVolume");
    ExpectTrue(migrated.typingIdleThresholdMs == 7000, "Legacy migration idleTriggerSeconds -> typingIdleThresholdMs");
}

} // namespace

int main() {
    TestBasicConversions();
    TestShiftedPunctuationAndMixedDigits();
    TestLegacyShiftRRialLigatures();
    TestRuntimeToUnicodeExIntrospectionIfInstalled();
    TestConfigJsonRoundTrip();

    if (g_failures == 0) {
        std::cout << "All FarsiTypeGuard unit tests PASSED.\n";
        return 0;
    }
    std::cerr << g_failures << " unit test(s) FAILED.\n";
    return 1;
}
