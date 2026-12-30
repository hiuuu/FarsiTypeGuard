#pragma once

#include "core/Types.h"
#include <windows.h>
#include <filesystem>
#include <mutex>

namespace ftg::core {

/// Manages %APPDATA%\FarsiTypeGuard\config.json with zero-polling directory change hot-reload.
class ConfigManager {
public:
    ConfigManager() = default;
    ~ConfigManager();

    ConfigManager(const ConfigManager&) = delete;
    ConfigManager& operator=(const ConfigManager&) = delete;

    /// Initializes path (%APPDATA%\FarsiTypeGuard\config.json), loads or creates default config.
    bool Initialize(HWND notifyHwnd);

    /// Stops directory watcher cleanly.
    void Shutdown();

    /// Reloads config from disk if valid. Returns true if loaded cleanly.
    bool Reload();

    /// Persists current in-memory config to disk.
    bool Save();

    [[nodiscard]] AppConfig Get() const;
    void Set(const AppConfig& cfg);

    [[nodiscard]] std::filesystem::path GetConfigPath() const;

    /// Static serialization/deserialization helpers (testable without APPDATA side effects).
    [[nodiscard]] static std::string ToJson(const AppConfig& cfg);
    [[nodiscard]] static bool FromJson(std::string_view jsonText, AppConfig& outCfg);

private:
    static VOID CALLBACK OnDirChanged(PVOID lpParameter, BOOLEAN timerOrWaitFired);
    void StartWatcher();

    mutable std::mutex m_mutex;
    AppConfig m_config;
    std::filesystem::path m_dirPath;
    std::filesystem::path m_filePath;
    HWND m_notifyHwnd = nullptr;
    HANDLE m_dirNotifyHandle = INVALID_HANDLE_VALUE;
    HANDLE m_waitHandle = nullptr;
    bool m_ignoreNextChange = false;
};

} // namespace ftg::core
