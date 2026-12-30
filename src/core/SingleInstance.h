#pragma once

#include <windows.h>

namespace ftg::core {

/// Enforces single-instance execution via a named Windows Mutex.
class SingleInstance {
public:
    explicit SingleInstance(const wchar_t* mutexName) {
        m_mutex = CreateMutexW(nullptr, TRUE, mutexName);
        m_alreadyRunning = (m_mutex == nullptr) || (GetLastError() == ERROR_ALREADY_EXISTS);
    }

    ~SingleInstance() {
        if (m_mutex) {
            CloseHandle(m_mutex);
            m_mutex = nullptr;
        }
    }

    SingleInstance(const SingleInstance&) = delete;
    SingleInstance& operator=(const SingleInstance&) = delete;

    [[nodiscard]] bool IsAlreadyRunning() const noexcept { return m_alreadyRunning; }

private:
    HANDLE m_mutex = nullptr;
    bool m_alreadyRunning = false;
};

} // namespace ftg::core
