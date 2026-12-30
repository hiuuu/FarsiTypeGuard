#include "startup/StartupManager.h"
#include <windows.h>
#include <comdef.h>
#include <taskschd.h>

namespace ftg::startup {

namespace {

constexpr wchar_t kRunKeyPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

std::wstring GetCurrentExePath() {
    wchar_t buf[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return std::wstring(buf, len);
}

} // namespace

bool StartupManager::HasScheduledTask() {
    ITaskService* service = nullptr;
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service))) || !service) {
        return false;
    }

    bool found = false;
    if (SUCCEEDED(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()))) {
        ITaskFolder* root = nullptr;
        if (SUCCEEDED(service->GetFolder(_bstr_t(L"\\"), &root)) && root) {
            IRegisteredTask* task = nullptr;
            if (SUCCEEDED(root->GetTask(_bstr_t(kTaskName), &task)) && task) {
                found = true;
                task->Release();
            }
            root->Release();
        }
    }
    service->Release();
    return found;
}

bool StartupManager::RegisterScheduledTask(const std::wstring& exePath, bool highestRunLevel) {
    ITaskService* service = nullptr;
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service))) || !service) {
        return false;
    }

    bool ok = false;
    if (SUCCEEDED(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()))) {
        ITaskFolder* root = nullptr;
        if (SUCCEEDED(service->GetFolder(_bstr_t(L"\\"), &root)) && root) {
            ITaskDefinition* task = nullptr;
            if (SUCCEEDED(service->NewTask(0, &task)) && task) {
                IRegistrationInfo* regInfo = nullptr;
                if (SUCCEEDED(task->get_RegistrationInfo(&regInfo)) && regInfo) {
                    regInfo->put_Author(_bstr_t(L"FarsiTypeGuard"));
                    regInfo->Release();
                }

                IPrincipal* principal = nullptr;
                if (SUCCEEDED(task->get_Principal(&principal)) && principal) {
                    principal->put_LogonType(TASK_LOGON_INTERACTIVE_TOKEN);
                    principal->put_RunLevel(highestRunLevel ? TASK_RUNLEVEL_HIGHEST : TASK_RUNLEVEL_LUA);
                    principal->Release();
                }

                ITaskSettings* settings = nullptr;
                if (SUCCEEDED(task->get_Settings(&settings)) && settings) {
                    settings->put_DisallowStartIfOnBatteries(VARIANT_FALSE);
                    settings->put_StopIfGoingOnBatteries(VARIANT_FALSE);
                    settings->put_ExecutionTimeLimit(_bstr_t(L"PT0S"));
                    settings->put_MultipleInstances(TASK_INSTANCES_IGNORE_NEW);
                    settings->Release();
                }

                ITriggerCollection* triggers = nullptr;
                if (SUCCEEDED(task->get_Triggers(&triggers)) && triggers) {
                    ITrigger* trigger = nullptr;
                    if (SUCCEEDED(triggers->Create(TASK_TRIGGER_LOGON, &trigger)) && trigger) {
                        trigger->Release();
                    }
                    triggers->Release();
                }

                IActionCollection* actions = nullptr;
                if (SUCCEEDED(task->get_Actions(&actions)) && actions) {
                    IAction* action = nullptr;
                    if (SUCCEEDED(actions->Create(TASK_ACTION_EXEC, &action)) && action) {
                        IExecAction* exec = nullptr;
                        if (SUCCEEDED(action->QueryInterface(IID_PPV_ARGS(&exec))) && exec) {
                            exec->put_Path(_bstr_t(exePath.c_str()));
                            exec->Release();
                        }
                        action->Release();
                    }
                    actions->Release();
                }

                IRegisteredTask* registered = nullptr;
                const HRESULT hrReg = root->RegisterTaskDefinition(
                    _bstr_t(kTaskName),
                    task,
                    TASK_CREATE_OR_UPDATE,
                    _variant_t(),
                    _variant_t(),
                    TASK_LOGON_INTERACTIVE_TOKEN,
                    _variant_t(L""),
                    &registered);
                if (SUCCEEDED(hrReg) && registered) {
                    ok = true;
                    registered->Release();
                }
                task->Release();
            }
            root->Release();
        }
    }
    service->Release();
    return ok;
}

bool StartupManager::DeleteScheduledTask() {
    ITaskService* service = nullptr;
    if (FAILED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service))) || !service) {
        return false;
    }

    bool ok = false;
    if (SUCCEEDED(service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()))) {
        ITaskFolder* root = nullptr;
        if (SUCCEEDED(service->GetFolder(_bstr_t(L"\\"), &root)) && root) {
            const HRESULT hr = root->DeleteTask(_bstr_t(kTaskName), 0);
            ok = SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
            root->Release();
        }
    }
    service->Release();
    return ok;
}

bool StartupManager::HasRegistryRun() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return false;
    }
    const LSTATUS st = RegQueryValueExW(key, kRegValueName, nullptr, nullptr, nullptr, nullptr);
    RegCloseKey(key);
    return st == ERROR_SUCCESS;
}

bool StartupManager::SetRegistryRun(const std::wstring& exePath) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
        return false;
    }
    const std::wstring quoted = L"\"" + exePath + L"\"";
    const DWORD bytes = static_cast<DWORD>((quoted.size() + 1) * sizeof(wchar_t));
    const LSTATUS st = RegSetValueExW(key, kRegValueName, 0, REG_SZ, reinterpret_cast<const BYTE*>(quoted.c_str()), bytes);
    RegCloseKey(key);
    return st == ERROR_SUCCESS;
}

bool StartupManager::DeleteRegistryRun() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) {
        return true;
    }
    const LSTATUS st = RegDeleteValueW(key, kRegValueName);
    RegCloseKey(key);
    return st == ERROR_SUCCESS || st == ERROR_FILE_NOT_FOUND;
}

bool StartupManager::IsEnabled() {
    return ActiveMethod() != StartupMethod::None;
}

StartupMethod StartupManager::ActiveMethod() {
    if (HasScheduledTask()) return StartupMethod::ScheduledTask;
    if (HasRegistryRun()) return StartupMethod::RegistryRun;
    return StartupMethod::None;
}

bool StartupManager::Enable(bool requestElevatedTask) {
    const std::wstring exePath = GetCurrentExePath();
    if (exePath.empty()) return false;

    // 1. Prefer Windows Scheduled Task (elevated if requested and permitted)
    if (RegisterScheduledTask(exePath, requestElevatedTask)) {
        DeleteRegistryRun();
        return true;
    }
    // 2. Retry standard LUA scheduled task if elevated task failed due to non-admin
    if (requestElevatedTask && RegisterScheduledTask(exePath, false)) {
        DeleteRegistryRun();
        return true;
    }
    // 3. Automatic fallback to HKCU\...\Run
    return SetRegistryRun(exePath);
}

bool StartupManager::Disable() {
    const bool t = DeleteScheduledTask();
    const bool r = DeleteRegistryRun();
    return t || r;
}

} // namespace ftg::startup
