#include "core/ConfigManager.h"
#include "core/SingleInstance.h"
#include "core/Types.h"
#include "convert/LayoutConverter.h"
#include "input/EventMonitor.h"
#include "input/HotkeyManager.h"
#include "input/LanguageDetector.h"
#include "input/TextInjector.h"
#include "overlay/AudioCue.h"
#include "overlay/CaretIndicatorWindow.h"
#include "overlay/CaretResolver.h"
#include "plugins/ISpellCheckEngine.h"
#include "resources/resource.h"
#include "startup/StartupManager.h"
#include "ui/CharacterPaletteWindow.h"
#include "ui/HelpWindow.h"
#include "ui/TrayIcon.h"

#include <d2d1.h>
#include <dwrite.h>
#include <shellapi.h>
#include <windows.h>

#include <memory>
#include <string>

namespace {

constexpr wchar_t kCtrlClassName[] = L"FarsiTypeGuard_Controller";
constexpr UINT_PTR kDebounceTimerId = 201;
constexpr UINT_PTR kClipboardRestoreTimerId = 202;

struct AppState {
    HINSTANCE hInstance = nullptr;
    HWND ctrlHwnd = nullptr;
    UINT taskbarCreatedMsg = 0;

    ID2D1Factory* d2dFactory = nullptr;
    IDWriteFactory* dwriteFactory = nullptr;

    ftg::core::ConfigManager configMgr;
    ftg::input::LanguageDetector langDetector;
    ftg::input::EventMonitor eventMonitor;
    ftg::input::HotkeyManager hotkeyMgr;
    ftg::overlay::CaretResolver caretResolver;
    ftg::overlay::CaretIndicatorWindow caretIndicator;
    ftg::overlay::AudioCue audioCue;
    ftg::ui::CharacterPaletteWindow palette;
    ftg::ui::HelpWindow helpWindow;
    ftg::ui::TrayIcon trayIcon;

    // Future-proof spell-checker extension point
    std::unique_ptr<ftg::plugins::ISpellCheckEngine> spellEngine =
        std::make_unique<ftg::plugins::NullSpellCheckEngine>();

    ftg::DetectedLanguage lastLang{};
    HWND lastFocusHwnd = nullptr;
    HWND capturedTargetFg = nullptr;
    bool hasPendingFocusEvent = false;
    bool hasPendingOsLangSwitch = false;
    bool hasPendingKeyActivity = false;

    bool hasPendingClipboardRestore = false;
    ftg::input::ClipboardSnapshot clipboardBackup{};

    ftg::CaretPosition ResolveCaretWithFallback(HWND focusHwnd, DWORD focusThreadId) {
        POINT clickPt{};
        const bool hasClick = eventMonitor.TryGetLastClickAnchor(clickPt);
        return caretResolver.Resolve(focusHwnd, focusThreadId, hasClick ? &clickPt : nullptr);
    }

    void ApplyConfig(const ftg::AppConfig& cfg) {
        hotkeyMgr.RegisterAll(ctrlHwnd, cfg);
        const bool anyAudio = cfg.audioOnTypingStart || cfg.audioOnFocusChange || cfg.audioOnLanguageSwitch;
        audioCue.Configure(anyAudio, cfg.audioVolume);
        eventMonitor.ApplyConfig(cfg);
        if (!cfg.caretIndicatorEnabled) {
            caretIndicator.HideImmediate();
        }
    }

    ftg::PersianLayoutVariant ResolveActivePersianVariant(const ftg::AppConfig& cfg, const ftg::DetectedLanguage& lang) {
        if (cfg.layoutMode == ftg::LayoutModeSetting::Standard) return ftg::PersianLayoutVariant::Standard;
        if (cfg.layoutMode == ftg::LayoutModeSetting::Legacy) return ftg::PersianLayoutVariant::Legacy;
        if (lang.persianVariant != ftg::PersianLayoutVariant::Unknown) return lang.persianVariant;

        HKL enHkl = nullptr;
        HKL faHkl = nullptr;
        langDetector.FindInstalledHkls(enHkl, faHkl, ftg::PersianLayoutVariant::Unknown);
        if (faHkl) {
            return langDetector.ClassifyPersianHkl(faHkl);
        }
        return ftg::PersianLayoutVariant::Standard;
    }

    ftg::convert::LayoutConverter BuildConverter(const ftg::AppConfig& cfg, const ftg::DetectedLanguage& lang) {
        const auto variant = ResolveActivePersianVariant(cfg, lang);
        ftg::convert::LayoutConverter conv(variant, cfg.convertNormalizedRialToR);

        if (cfg.layoutMode == ftg::LayoutModeSetting::Auto) {
            HKL enHkl = nullptr;
            HKL faHkl = nullptr;
            langDetector.FindInstalledHkls(enHkl, faHkl, variant);
            if (enHkl && faHkl) {
                conv.ConfigureDynamic(enHkl, faHkl, variant, cfg.convertNormalizedRialToR);
            }
        }
        return conv;
    }

    void ScheduleClipboardRestore(const ftg::input::ClipboardSnapshot& backup) {
        clipboardBackup = backup;
        hasPendingClipboardRestore = true;
        SetTimer(ctrlHwnd, kClipboardRestoreTimerId, 200, nullptr);
    }

    void HandleLanguageRefresh(bool fromFocus, bool fromOsLangSwitch, bool fromTypingStart) {
        const ftg::AppConfig cfg = configMgr.Get();
        const ftg::DetectedLanguage cur = langDetector.DetectActive();

        const bool langChanged = (cur.hkl != lastLang.hkl) || (cur.category != lastLang.category);
        const bool focusChanged = (cur.focusHwnd != lastFocusHwnd);

        lastLang = cur;
        lastFocusHwnd = cur.focusHwnd;

        trayIcon.UpdateIndicator(cur);
        if (palette.IsVisible() && langChanged) {
            palette.UpdateLanguage(cur);
        }

        bool shouldPlayAudio = false;
        if (fromTypingStart && cfg.audioOnTypingStart) {
            shouldPlayAudio = true;
        } else if (fromOsLangSwitch && langChanged && cfg.audioOnLanguageSwitch) {
            shouldPlayAudio = true;
        } else if (fromFocus && (langChanged || focusChanged) && cfg.audioOnFocusChange) {
            shouldPlayAudio = true;
        }

        if (shouldPlayAudio && (cur.category == ftg::LangCategory::Persian || cur.category == ftg::LangCategory::English)) {
            audioCue.PlayForLanguage(cur.category == ftg::LangCategory::Persian);
        }

        const bool shouldShowPill = langChanged || (fromFocus && focusChanged) || fromOsLangSwitch || fromTypingStart;
        if (shouldShowPill && cfg.caretIndicatorEnabled) {
            const ftg::CaretPosition caret = ResolveCaretWithFallback(cur.focusHwnd, cur.focusThreadId);
            caretIndicator.ShowLanguagePill(cur, caret, cfg.caretFadeDelayMs);
        }
    }

    void SwitchLanguageByCapsLock() {
        const ftg::AppConfig cfg = configMgr.Get();
        const ftg::DetectedLanguage cur = langDetector.DetectActive();

        ftg::PersianLayoutVariant preferred = ftg::PersianLayoutVariant::Unknown;
        if (cfg.layoutMode == ftg::LayoutModeSetting::Standard) preferred = ftg::PersianLayoutVariant::Standard;
        else if (cfg.layoutMode == ftg::LayoutModeSetting::Legacy) preferred = ftg::PersianLayoutVariant::Legacy;

        HKL enHkl = nullptr;
        HKL faHkl = nullptr;
        langDetector.FindInstalledHkls(enHkl, faHkl, preferred);

        HKL nextHkl = (cur.category == ftg::LangCategory::Persian) ? enHkl : faHkl;
        if (!nextHkl) return;

        ftg::input::LanguageDetector::SwitchWindowLayout(cur.focusHwnd, nextHkl);

        ftg::DetectedLanguage nextLang = cur;
        nextLang.hkl = nextHkl;
        if (nextHkl == faHkl) {
            nextLang.category = ftg::LangCategory::Persian;
            nextLang.persianVariant = langDetector.ClassifyPersianHkl(faHkl);
            nextLang.shortCode = L"FA";
            nextLang.badgeText = L"\u0641\u0627";
        } else {
            nextLang.category = ftg::LangCategory::English;
            nextLang.persianVariant = ftg::PersianLayoutVariant::Unknown;
            nextLang.shortCode = L"EN";
            nextLang.badgeText = L"EN";
        }

        lastLang = nextLang;
        lastFocusHwnd = nextLang.focusHwnd;
        trayIcon.UpdateIndicator(nextLang);
        if (palette.IsVisible()) {
            palette.UpdateLanguage(nextLang);
        }

        eventMonitor.ArmTypingStartCue();

        if (cfg.caretIndicatorEnabled) {
            const ftg::CaretPosition caret = ResolveCaretWithFallback(nextLang.focusHwnd, nextLang.focusThreadId);
            caretIndicator.ShowLanguagePill(nextLang, caret, cfg.caretFadeDelayMs);
        }
        if (cfg.audioOnLanguageSwitch) {
            audioCue.PlayForLanguage(nextLang.category == ftg::LangCategory::Persian);
        }
    }

    void OpenConfigFile() {
        const auto path = configMgr.GetConfigPath().wstring();
        ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }

    void OpenHelpWindow(ftg::ui::HelpTab tab = ftg::ui::HelpTab::ShortcutsGuide) {
        DismissPaletteIfUnpinned();
        helpWindow.Show(configMgr.Get(), tab);
    }

    void TogglePalette() {
        if (palette.IsVisible()) {
            palette.Hide();
            eventMonitor.SetPaletteState(false, palette.IsPinned(), RECT{});
            return;
        }
        capturedTargetFg = GetForegroundWindow();
        const ftg::DetectedLanguage lang = langDetector.DetectActive();
        lastLang = lang;
        trayIcon.UpdateIndicator(lang);
        const ftg::CaretPosition caret = ResolveCaretWithFallback(lang.focusHwnd, lang.focusThreadId);
        palette.ShowNearCaret(lang, caret, configMgr.Get());
        eventMonitor.SetPaletteState(true, palette.IsPinned(), palette.GetWindowRectScreen());
    }

    void DismissPaletteIfUnpinned() {
        if (palette.IsVisible() && !palette.IsPinned()) {
            palette.Hide();
            eventMonitor.SetPaletteState(false, false, RECT{});
        }
    }

    void ExecuteConvertSelection() {
        const ftg::AppConfig cfg = configMgr.Get();
        const HWND expectedFg = capturedTargetFg ? capturedTargetFg : GetForegroundWindow();
        ftg::input::TextInjector::EnsureForegroundTarget(expectedFg, palette.GetHwnd());
        const ftg::DetectedLanguage lang = langDetector.DetectActive();

        std::wstring selected;
        ftg::input::ClipboardSnapshot backup;
        if (!ftg::input::TextInjector::CopySelection(ctrlHwnd, selected, backup, 150)) {
            ftg::input::TextInjector::RestoreClipboardText(ctrlHwnd, backup);
            return;
        }

        const ftg::convert::LayoutConverter conv = BuildConverter(cfg, lang);
        const ftg::convert::ConvertResult res = conv.ConvertAuto(selected);

        if (!ftg::input::TextInjector::PasteReplacement(ctrlHwnd, res.text)) {
            ftg::input::TextInjector::RestoreClipboardText(ctrlHwnd, backup);
            return;
        }
        ScheduleClipboardRestore(backup);

        const bool targetIsPersian = (res.appliedDirection == ftg::convert::ConvertDirection::EnToFa);
        if (cfg.autoSwitchLayoutAfterConvert) {
            HKL enHkl = nullptr;
            HKL faHkl = nullptr;
            langDetector.FindInstalledHkls(enHkl, faHkl, conv.Variant());
            HKL targetHkl = targetIsPersian ? faHkl : enHkl;
            if (targetHkl) {
                ftg::input::LanguageDetector::SwitchWindowLayout(lang.focusHwnd, targetHkl);
            }
        }

        if (cfg.caretIndicatorEnabled) {
            const ftg::CaretPosition caret = ResolveCaretWithFallback(lang.focusHwnd, lang.focusThreadId);
            const std::wstring badge = targetIsPersian
                ? L"\u062A\u0628\u062F\u06CC\u0644 \u0634\u062F \u2190 \u0641\u0627"
                : L"Converted \u2192 EN";
            caretIndicator.ShowConversionBadge(badge, targetIsPersian, caret, 1500);
        }
        if (cfg.audioOnTypingStart || cfg.audioOnLanguageSwitch) {
            audioCue.PlayForLanguage(targetIsPersian);
        }
    }

    void OnPaletteAction(const ftg::ui::PaletteButton& btn) {
        const ftg::AppConfig cfg = configMgr.Get();
        switch (btn.action) {
            case ftg::ui::PaletteActionType::Close:
                palette.SetPinned(false);
                palette.Hide();
                eventMonitor.SetPaletteState(false, false, RECT{});
                return;

            case ftg::ui::PaletteActionType::OpenHelp:
                PostMessageW(ctrlHwnd, ftg::WM_APP_OPEN_HELP, 0, 0);
                return;

            case ftg::ui::PaletteActionType::OpenDonate:
                PostMessageW(ctrlHwnd, ftg::WM_APP_OPEN_DONATE, 0, 0);
                return;

            case ftg::ui::PaletteActionType::TogglePin:
                palette.SetPinned(!palette.IsPinned());
                eventMonitor.SetPaletteState(palette.IsVisible(), palette.IsPinned(), palette.GetWindowRectScreen());
                return;

            case ftg::ui::PaletteActionType::ConvertSelection:
                if (cfg.autoHidePaletteOnInsert && !palette.IsPinned()) {
                    palette.Hide();
                    eventMonitor.SetPaletteState(false, false, RECT{});
                }
                PostMessageW(ctrlHwnd, ftg::WM_APP_TRIGGER_CONVERT, 0, 0);
                return;

            case ftg::ui::PaletteActionType::SmartWrapGuillemets: {
                ftg::input::TextInjector::EnsureForegroundTarget(capturedTargetFg, palette.GetHwnd());
                std::wstring selected;
                ftg::input::ClipboardSnapshot backup;
                if (ftg::input::TextInjector::CopySelection(ctrlHwnd, selected, backup, 95)) {
                    const std::wstring wrapped = L"\u00AB" + selected + L"\u00BB";
                    if (ftg::input::TextInjector::PasteReplacement(ctrlHwnd, wrapped)) {
                        ScheduleClipboardRestore(backup);
                    } else {
                        ftg::input::TextInjector::RestoreClipboardText(ctrlHwnd, backup);
                    }
                } else {
                    ftg::input::TextInjector::RestoreClipboardText(ctrlHwnd, backup);
                    ftg::input::TextInjector::SendUnicodeText(L"\u00AB\u00BB");
                    ftg::input::TextInjector::SendLeftArrows(1);
                }
                break;
            }

            case ftg::ui::PaletteActionType::InsertText:
            default:
                ftg::input::TextInjector::EnsureForegroundTarget(capturedTargetFg, palette.GetHwnd());
                ftg::input::TextInjector::SendUnicodeText(btn.insertText);
                break;
        }

        if (cfg.autoHidePaletteOnInsert && !palette.IsPinned()) {
            palette.Hide();
            eventMonitor.SetPaletteState(false, false, RECT{});
        }
    }

    void OnTrayCommand(UINT cmd) {
        ftg::AppConfig cfg = configMgr.Get();
        switch (cmd) {
            case ftg::ui::IDM_OPEN_PALETTE:
                TogglePalette();
                break;
            case ftg::ui::IDM_CONVERT_SELECTION:
                ExecuteConvertSelection();
                break;
            case ftg::ui::IDM_SWITCH_LANGUAGE:
                SwitchLanguageByCapsLock();
                break;
            case ftg::ui::IDM_TOGGLE_CARET_IND:
                cfg.caretIndicatorEnabled = !cfg.caretIndicatorEnabled;
                configMgr.Set(cfg);
                ApplyConfig(cfg);
                break;
            case ftg::ui::IDM_TOGGLE_AUDIO_CUE:
                cfg.audioOnTypingStart = !cfg.audioOnTypingStart;
                configMgr.Set(cfg);
                ApplyConfig(cfg);
                break;
            case ftg::ui::IDM_TOGGLE_CAPS_SWITCH:
                cfg.capsLockSwitchEnabled = !cfg.capsLockSwitchEnabled;
                configMgr.Set(cfg);
                ApplyConfig(cfg);
                break;
            case ftg::ui::IDM_LAYOUT_AUTO:
                cfg.layoutMode = ftg::LayoutModeSetting::Auto;
                configMgr.Set(cfg);
                break;
            case ftg::ui::IDM_LAYOUT_STANDARD:
                cfg.layoutMode = ftg::LayoutModeSetting::Standard;
                configMgr.Set(cfg);
                break;
            case ftg::ui::IDM_LAYOUT_LEGACY:
                cfg.layoutMode = ftg::LayoutModeSetting::Legacy;
                configMgr.Set(cfg);
                break;
            case ftg::ui::IDM_TOGGLE_STARTUP:
                if (ftg::startup::StartupManager::IsEnabled()) {
                    ftg::startup::StartupManager::Disable();
                } else {
                    ftg::startup::StartupManager::Enable(cfg.runElevatedStartupTask);
                }
                break;
            case ftg::ui::IDM_OPEN_HELP:
                OpenHelpWindow(ftg::ui::HelpTab::ShortcutsGuide);
                break;
            case ftg::ui::IDM_OPEN_DONATE:
                OpenHelpWindow(ftg::ui::HelpTab::DonateLicense);
                break;
            case ftg::ui::IDM_OPEN_SETTINGS_JSON:
                OpenConfigFile();
                break;
            case ftg::ui::IDM_EXIT:
                PostQuitMessage(0);
                break;
            default:
                break;
        }
    }
};

LRESULT CALLBACK ControllerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* app = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        const auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<AppState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        return TRUE;
    }
    if (!app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    if (app->taskbarCreatedMsg != 0 && msg == app->taskbarCreatedMsg) {
        app->trayIcon.Shutdown();
        app->trayIcon.Initialize(hwnd, app->d2dFactory, app->dwriteFactory);
        app->trayIcon.UpdateIndicator(app->lastLang);
        return 0;
    }

    switch (msg) {
        case WM_HOTKEY:
            if (wParam == ftg::input::HotkeyManager::kPaletteHotkeyId) {
                app->TogglePalette();
            } else if (wParam == ftg::input::HotkeyManager::kConvertHotkeyId) {
                app->ExecuteConvertSelection();
            }
            return 0;

        case ftg::WM_APP_FOCUS_OR_LAYOUT:
            app->hasPendingFocusEvent = true;
            SetTimer(hwnd, kDebounceTimerId, 45, nullptr);
            return 0;

        case ftg::WM_APP_OS_LANG_SWITCH:
            app->hasPendingOsLangSwitch = true;
            SetTimer(hwnd, kDebounceTimerId, 45, nullptr);
            return 0;

        case ftg::WM_APP_KEY_ACTIVITY:
            app->hasPendingKeyActivity = true;
            SetTimer(hwnd, kDebounceTimerId, 35, nullptr);
            return 0;

        case ftg::WM_APP_SWITCH_LANGUAGE:
            app->SwitchLanguageByCapsLock();
            return 0;

        case ftg::WM_APP_TOGGLE_PALETTE:
            app->TogglePalette();
            return 0;

        case ftg::WM_APP_OPEN_HELP:
            app->OpenHelpWindow(ftg::ui::HelpTab::ShortcutsGuide);
            return 0;

        case ftg::WM_APP_OPEN_DONATE:
            app->OpenHelpWindow(ftg::ui::HelpTab::DonateLicense);
            return 0;

        case ftg::WM_APP_DISMISS_PALETTE:
            app->DismissPaletteIfUnpinned();
            return 0;

        case ftg::WM_APP_PALETTE_KEY:
            app->palette.HandleKey(static_cast<UINT>(wParam));
            return 0;

        case ftg::WM_APP_TRIGGER_CONVERT:
            app->ExecuteConvertSelection();
            return 0;

        case ftg::WM_APP_CONFIG_RELOADED:
            if (app->configMgr.Reload()) {
                app->ApplyConfig(app->configMgr.Get());
            }
            return 0;

        case ftg::WM_APP_TRAY_ICON: {
            const UINT ev = LOWORD(lParam);
            if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) {
                app->trayIcon.ShowContextMenu(
                    app->configMgr.Get(),
                    ftg::startup::StartupManager::IsEnabled());
            } else if (ev == WM_LBUTTONDBLCLK) {
                app->TogglePalette();
            }
            return 0;
        }

        case WM_COMMAND:
            app->OnTrayCommand(LOWORD(wParam));
            return 0;

        case WM_TIMER:
            if (wParam == kDebounceTimerId) {
                KillTimer(hwnd, kDebounceTimerId);
                const bool focusEvent = app->hasPendingFocusEvent;
                const bool osLangSwitch = app->hasPendingOsLangSwitch;
                const bool keyActivity = app->hasPendingKeyActivity;
                app->hasPendingFocusEvent = false;
                app->hasPendingOsLangSwitch = false;
                app->hasPendingKeyActivity = false;
                app->HandleLanguageRefresh(focusEvent, osLangSwitch, keyActivity);
            } else if (wParam == kClipboardRestoreTimerId) {
                KillTimer(hwnd, kClipboardRestoreTimerId);
                if (app->hasPendingClipboardRestore) {
                    app->hasPendingClipboardRestore = false;
                    ftg::input::TextInjector::RestoreClipboardText(hwnd, app->clipboardBackup);
                }
            }
            return 0;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    ftg::core::SingleInstance instance(L"Local\\FarsiTypeGuard_SingleInstance_Mutex");
    if (instance.IsAlreadyRunning()) {
        return 0;
    }

    const HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    AppState app;
    app.hInstance = hInstance;
    app.taskbarCreatedMsg = RegisterWindowMessageW(L"TaskbarCreated");

    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &app.d2dFactory)) ||
        FAILED(DWriteCreateFactory(
            DWRITE_FACTORY_TYPE_SHARED,
            __uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(&app.dwriteFactory)))) {
        if (app.dwriteFactory) app.dwriteFactory->Release();
        if (app.d2dFactory) app.d2dFactory->Release();
        if (SUCCEEDED(hrCo)) CoUninitialize();
        return 1;
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &ControllerWndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APP_ICON));
    wc.lpszClassName = kCtrlClassName;
    RegisterClassExW(&wc);

    app.ctrlHwnd = CreateWindowExW(
        0, kCtrlClassName, L"FarsiTypeGuard",
        WS_POPUP, 0, 0, 0, 0,
        nullptr, nullptr, hInstance, &app);
    if (!app.ctrlHwnd) {
        app.dwriteFactory->Release();
        app.d2dFactory->Release();
        if (SUCCEEDED(hrCo)) CoUninitialize();
        return 1;
    }

    app.configMgr.Initialize(app.ctrlHwnd);
    const ftg::AppConfig cfg = app.configMgr.Get();

    app.caretResolver.Initialize();
    app.caretIndicator.Create(hInstance, app.d2dFactory, app.dwriteFactory);
    app.palette.Create(
        hInstance, app.d2dFactory, app.dwriteFactory,
        [&app](const ftg::ui::PaletteButton& btn) { app.OnPaletteAction(btn); },
        [&app](const RECT& newRc) {
            app.eventMonitor.SetPaletteState(app.palette.IsVisible(), app.palette.IsPinned(), newRc);
        });
    app.helpWindow.Initialize(
        hInstance, app.d2dFactory, app.dwriteFactory,
        [&app]() { app.OpenConfigFile(); });
    app.trayIcon.Initialize(app.ctrlHwnd, app.d2dFactory, app.dwriteFactory);
    app.eventMonitor.Start(app.ctrlHwnd, hInstance, cfg);
    app.ApplyConfig(cfg);

    app.lastLang = app.langDetector.DetectActive();
    app.trayIcon.UpdateIndicator(app.lastLang);

    if (!cfg.hasSeenHelp) {
        app.OpenHelpWindow();
        ftg::AppConfig seenCfg = cfg;
        seenCfg.hasSeenHelp = true;
        app.configMgr.Set(seenCfg);
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    app.hotkeyMgr.UnregisterAll(app.ctrlHwnd);
    app.eventMonitor.Stop();
    app.trayIcon.Shutdown();
    app.helpWindow.Close();
    app.palette.Destroy();
    app.caretIndicator.Destroy();
    app.caretResolver.Shutdown();
    app.audioCue.Shutdown();
    app.configMgr.Shutdown();

    DestroyWindow(app.ctrlHwnd);
    if (app.dwriteFactory) app.dwriteFactory->Release();
    if (app.d2dFactory) app.d2dFactory->Release();
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return static_cast<int>(msg.wParam);
}
