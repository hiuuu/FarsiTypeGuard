#include "core/ConfigManager.h"
#include "core/JsonLite.h"
#include "core/StringUtils.h"
#include <shlobj.h>
#include <algorithm>
#include <fstream>

namespace ftg::core {

namespace {

std::string LayoutModeToString(LayoutModeSetting mode) {
    switch (mode) {
        case LayoutModeSetting::Standard: return "Standard";
        case LayoutModeSetting::Legacy: return "Legacy";
        case LayoutModeSetting::Auto:
        default: return "Auto";
    }
}

LayoutModeSetting StringToLayoutMode(std::string_view s) {
    const std::wstring lower = ToLowerAscii(Utf8ToWide(s));
    if (lower == L"standard") return LayoutModeSetting::Standard;
    if (lower == L"legacy") return LayoutModeSetting::Legacy;
    return LayoutModeSetting::Auto;
}

} // namespace

ConfigManager::~ConfigManager() {
    Shutdown();
}

bool ConfigManager::Initialize(HWND notifyHwnd) {
    m_notifyHwnd = notifyHwnd;

    PWSTR appData = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appData)) && appData) {
        m_dirPath = std::filesystem::path(appData) / L"FarsiTypeGuard";
        CoTaskMemFree(appData);
    } else {
        m_dirPath = std::filesystem::current_path();
    }

    std::error_code ec;
    std::filesystem::create_directories(m_dirPath, ec);
    m_filePath = m_dirPath / L"config.json";

    if (!std::filesystem::exists(m_filePath, ec)) {
        Save();
    } else {
        Reload();
    }

    StartWatcher();
    return true;
}

void ConfigManager::Shutdown() {
    if (m_waitHandle) {
        UnregisterWaitEx(m_waitHandle, INVALID_HANDLE_VALUE);
        m_waitHandle = nullptr;
    }
    if (m_dirNotifyHandle != INVALID_HANDLE_VALUE) {
        FindCloseChangeNotification(m_dirNotifyHandle);
        m_dirNotifyHandle = INVALID_HANDLE_VALUE;
    }
}

void ConfigManager::StartWatcher() {
    if (!m_notifyHwnd || m_dirPath.empty()) return;

    m_dirNotifyHandle = FindFirstChangeNotificationW(
        m_dirPath.c_str(), FALSE, FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_FILE_NAME);
    if (m_dirNotifyHandle == INVALID_HANDLE_VALUE) return;

    RegisterWaitForSingleObject(
        &m_waitHandle,
        m_dirNotifyHandle,
        &ConfigManager::OnDirChanged,
        this,
        INFINITE,
        WT_EXECUTEDEFAULT);
}

VOID CALLBACK ConfigManager::OnDirChanged(PVOID lpParameter, BOOLEAN) {
    auto* self = static_cast<ConfigManager*>(lpParameter);
    if (!self) return;

    if (self->m_dirNotifyHandle != INVALID_HANDLE_VALUE) {
        FindNextChangeNotification(self->m_dirNotifyHandle);
    }

    bool skip = false;
    {
        std::lock_guard lock(self->m_mutex);
        if (self->m_ignoreNextChange) {
            self->m_ignoreNextChange = false;
            skip = true;
        }
    }
    if (!skip && self->m_notifyHwnd) {
        PostMessageW(self->m_notifyHwnd, WM_APP_CONFIG_RELOADED, 0, 0);
    }
}

bool ConfigManager::Reload() {
    std::ifstream in(m_filePath, std::ios::binary);
    if (!in) return false;
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    AppConfig parsed = Get();
    if (!FromJson(content, parsed)) {
        return false;
    }
    std::lock_guard lock(m_mutex);
    m_config = std::move(parsed);
    return true;
}

bool ConfigManager::Save() {
    AppConfig snap;
    {
        std::lock_guard lock(m_mutex);
        snap = m_config;
        m_ignoreNextChange = true;
    }
    const std::string json = ToJson(snap);
    std::ofstream out(m_filePath, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::lock_guard lock(m_mutex);
        m_ignoreNextChange = false;
        return false;
    }
    out.write(json.data(), static_cast<std::streamsize>(json.size()));
    return out.good();
}

AppConfig ConfigManager::Get() const {
    std::lock_guard lock(m_mutex);
    return m_config;
}

void ConfigManager::Set(const AppConfig& cfg) {
    {
        std::lock_guard lock(m_mutex);
        m_config = cfg;
    }
    Save();
}

std::filesystem::path ConfigManager::GetConfigPath() const {
    return m_filePath;
}

std::string ConfigManager::ToJson(const AppConfig& cfg) {
    JsonValue::Object obj;
    obj["altCapsPalette"] = JsonValue{cfg.altCapsPalette};
    obj["audioOnFocusChange"] = JsonValue{cfg.audioOnFocusChange};
    obj["audioOnLanguageSwitch"] = JsonValue{cfg.audioOnLanguageSwitch};
    obj["audioOnTypingStart"] = JsonValue{cfg.audioOnTypingStart};
    obj["audioVolume"] = JsonValue{cfg.audioVolume};
    obj["autoHidePaletteOnInsert"] = JsonValue{cfg.autoHidePaletteOnInsert};
    obj["autoSwitchLayoutAfterConvert"] = JsonValue{cfg.autoSwitchLayoutAfterConvert};
    obj["capsLockSwitchEnabled"] = JsonValue{cfg.capsLockSwitchEnabled};
    obj["caretFadeDelayMs"] = JsonValue{static_cast<int64_t>(cfg.caretFadeDelayMs)};
    obj["caretIndicatorEnabled"] = JsonValue{cfg.caretIndicatorEnabled};
    obj["convertHotkey"] = JsonValue{WideToUtf8(cfg.convertHotkey)};
    obj["convertNormalizedRialToR"] = JsonValue{cfg.convertNormalizedRialToR};
    obj["ctrlCapsConvert"] = JsonValue{cfg.ctrlCapsConvert};
    obj["hasSeenHelp"] = JsonValue{cfg.hasSeenHelp};
    obj["layoutMode"] = JsonValue{LayoutModeToString(cfg.layoutMode)};
    obj["paletteHotkey"] = JsonValue{WideToUtf8(cfg.paletteHotkey)};
    obj["rightCtrlTapPalette"] = JsonValue{cfg.rightCtrlTapPalette};
    obj["runElevatedStartupTask"] = JsonValue{cfg.runElevatedStartupTask};
    obj["typingIdleThresholdMs"] = JsonValue{static_cast<int64_t>(cfg.typingIdleThresholdMs)};
    return SerializeJsonObject(obj);
}

bool ConfigManager::FromJson(std::string_view jsonText, AppConfig& outCfg) {
    JsonValue root;
    if (!ParseJson(jsonText, root) || !root.IsObject()) {
        return false;
    }

    AppConfig cfg;
    cfg.capsLockSwitchEnabled = root.GetBool("capsLockSwitchEnabled", cfg.capsLockSwitchEnabled);
    cfg.ctrlCapsConvert = root.GetBool("ctrlCapsConvert", cfg.ctrlCapsConvert);
    cfg.altCapsPalette = root.GetBool("altCapsPalette", cfg.altCapsPalette);
    cfg.rightCtrlTapPalette = root.GetBool("rightCtrlTapPalette", cfg.rightCtrlTapPalette);
    cfg.paletteHotkey = Utf8ToWide(root.GetString("paletteHotkey", WideToUtf8(cfg.paletteHotkey)));
    cfg.convertHotkey = Utf8ToWide(root.GetString("convertHotkey", WideToUtf8(cfg.convertHotkey)));

    cfg.caretIndicatorEnabled = root.GetBool("caretIndicatorEnabled", cfg.caretIndicatorEnabled);
    cfg.caretFadeDelayMs = std::clamp(root.GetInt("caretFadeDelayMs", cfg.caretFadeDelayMs), 300, 10000);

    // Granular audio flags with backwards-compatible fallback from legacy config keys
    if (root.HasKey("audioOnTypingStart")) {
        cfg.audioOnTypingStart = root.GetBool("audioOnTypingStart", cfg.audioOnTypingStart);
    } else if (root.HasKey("audioCueEnabled")) {
        cfg.audioOnTypingStart = root.GetBool("audioCueEnabled", cfg.audioOnTypingStart);
    }
    cfg.audioOnFocusChange = root.GetBool("audioOnFocusChange", cfg.audioOnFocusChange);
    cfg.audioOnLanguageSwitch = root.GetBool("audioOnLanguageSwitch", cfg.audioOnLanguageSwitch);

    if (root.HasKey("typingIdleThresholdMs")) {
        cfg.typingIdleThresholdMs = std::clamp(root.GetInt("typingIdleThresholdMs", cfg.typingIdleThresholdMs), 300, 120000);
    } else if (root.HasKey("idleTriggerSeconds")) {
        const int legacySec = std::clamp(root.GetInt("idleTriggerSeconds", 5), 1, 120);
        cfg.typingIdleThresholdMs = legacySec * 1000;
    }

    if (root.HasKey("audioVolume")) {
        cfg.audioVolume = std::clamp(root.GetDouble("audioVolume", cfg.audioVolume), 0.0, 1.0);
    } else if (root.HasKey("audioCueVolumePercent")) {
        const int legacyPct = std::clamp(root.GetInt("audioCueVolumePercent", 25), 0, 100);
        cfg.audioVolume = static_cast<double>(legacyPct) / 100.0;
    }

    cfg.layoutMode = StringToLayoutMode(root.GetString("layoutMode", "Auto"));
    cfg.convertNormalizedRialToR = root.GetBool("convertNormalizedRialToR", cfg.convertNormalizedRialToR);
    cfg.autoSwitchLayoutAfterConvert = root.GetBool("autoSwitchLayoutAfterConvert", cfg.autoSwitchLayoutAfterConvert);
    cfg.autoHidePaletteOnInsert = root.GetBool("autoHidePaletteOnInsert", cfg.autoHidePaletteOnInsert);
    cfg.runElevatedStartupTask = root.GetBool("runElevatedStartupTask", cfg.runElevatedStartupTask);
    cfg.hasSeenHelp = root.GetBool("hasSeenHelp", cfg.hasSeenHelp);

    outCfg = std::move(cfg);
    return true;
}

} // namespace ftg::core
