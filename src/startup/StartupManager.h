#pragma once

#include <string>

namespace ftg::startup {

enum class StartupMethod {
    None = 0,
    ScheduledTask,
    RegistryRun
};

/// Manages interactive At-Logon startup via Windows Scheduled Task (COM ITaskService)
/// with automatic fallback to HKCU\...\Run when non-admin.
class StartupManager {
public:
    static constexpr const wchar_t* kTaskName = L"FarsiTypeGuard";
    static constexpr const wchar_t* kRegValueName = L"FarsiTypeGuard";

    [[nodiscard]] static bool IsEnabled();
    [[nodiscard]] static StartupMethod ActiveMethod();
    static bool Enable(bool requestElevatedTask);
    static bool Disable();

private:
    static bool RegisterScheduledTask(const std::wstring& exePath, bool highestRunLevel);
    static bool DeleteScheduledTask();
    static bool HasScheduledTask();

    static bool SetRegistryRun(const std::wstring& exePath);
    static bool DeleteRegistryRun();
    static bool HasRegistryRun();
};

} // namespace ftg::startup
