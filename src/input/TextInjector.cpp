#include "input/TextInjector.h"
#include "core/Types.h"
#include <cstring>
#include <vector>

namespace ftg::input {

namespace {

void SendKeyComboCtrl(WORD vk) {
    INPUT inputs[4]{};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_CONTROL;
    inputs[0].ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;

    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = vk;
    inputs[1].ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;

    inputs[2].type = INPUT_KEYBOARD;
    inputs[2].ki.wVk = vk;
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;
    inputs[2].ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;

    inputs[3].type = INPUT_KEYBOARD;
    inputs[3].ki.wVk = VK_CONTROL;
    inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;
    inputs[3].ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;

    SendInput(4, inputs, sizeof(INPUT));
}

bool OpenClipboardWithRetry(HWND owner, int attempts = 5) {
    for (int i = 0; i < attempts; ++i) {
        if (OpenClipboard(owner)) return true;
        Sleep(10);
    }
    return false;
}

} // namespace

void TextInjector::EnsureForegroundTarget(HWND expectedTargetFg, HWND paletteHwnd) {
    if (!expectedTargetFg || !IsWindow(expectedTargetFg)) return;
    const HWND curFg = GetForegroundWindow();
    if (curFg == expectedTargetFg) return;
    if (curFg == nullptr || curFg == paletteHwnd) {
        SetForegroundWindow(expectedTargetFg);
        Sleep(8);
    }
}

void TextInjector::ReleaseModifiersCleanly() {
    constexpr WORD kMods[] = {
        VK_LCONTROL, VK_RCONTROL, VK_CONTROL,
        VK_LMENU, VK_RMENU, VK_MENU,
        VK_LSHIFT, VK_RSHIFT, VK_SHIFT,
        VK_LWIN, VK_RWIN
    };

    std::vector<INPUT> inputs;
    for (WORD vk : kMods) {
        if (GetAsyncKeyState(vk) & 0x8000) {
            INPUT in{};
            in.type = INPUT_KEYBOARD;
            in.ki.wVk = vk;
            in.ki.dwFlags = KEYEVENTF_KEYUP;
            in.ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;
            inputs.push_back(in);
        }
    }
    if (!inputs.empty()) {
        SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
        Sleep(12);
    }
}

bool TextInjector::SendUnicodeText(std::wstring_view text) {
    if (text.empty()) return true;
    ReleaseModifiersCleanly();

    std::vector<INPUT> inputs;
    inputs.reserve(text.size() * 2);
    for (wchar_t ch : text) {
        INPUT down{};
        down.type = INPUT_KEYBOARD;
        down.ki.wScan = static_cast<WORD>(ch);
        down.ki.dwFlags = KEYEVENTF_UNICODE;
        down.ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;
        inputs.push_back(down);

        INPUT up = down;
        up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        up.ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;
        inputs.push_back(up);
    }

    const UINT sent = SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
    return sent == inputs.size();
}

void TextInjector::SendLeftArrows(int count) {
    if (count <= 0) return;
    std::vector<INPUT> inputs;
    inputs.reserve(static_cast<size_t>(count) * 2);
    for (int i = 0; i < count; ++i) {
        INPUT down{};
        down.type = INPUT_KEYBOARD;
        down.ki.wVk = VK_LEFT;
        down.ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;
        inputs.push_back(down);

        INPUT up = down;
        up.ki.dwFlags = KEYEVENTF_KEYUP;
        up.ki.dwExtraInfo = ftg::kInjectedExtraInfoMagic;
        inputs.push_back(up);
    }
    SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
}

ClipboardSnapshot TextInjector::SnapshotClipboardText(HWND owner) {
    ClipboardSnapshot snap;
    if (!OpenClipboardWithRetry(owner)) return snap;

    if (IsClipboardFormatAvailable(CF_UNICODETEXT)) {
        HANDLE hData = GetClipboardData(CF_UNICODETEXT);
        if (hData) {
            if (const auto* ptr = static_cast<const wchar_t*>(GlobalLock(hData))) {
                snap.hadUnicodeText = true;
                snap.text = ptr;
                GlobalUnlock(hData);
            }
        }
    }
    CloseClipboard();
    return snap;
}

bool TextInjector::WriteClipboardText(HWND owner, std::wstring_view text) {
    if (!OpenClipboardWithRetry(owner)) return false;
    EmptyClipboard();

    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hMem) {
        CloseClipboard();
        return false;
    }

    void* dst = GlobalLock(hMem);
    if (!dst) {
        GlobalFree(hMem);
        CloseClipboard();
        return false;
    }
    std::memcpy(dst, text.data(), text.size() * sizeof(wchar_t));
    static_cast<wchar_t*>(dst)[text.size()] = L'\0';
    GlobalUnlock(hMem);

    if (!SetClipboardData(CF_UNICODETEXT, hMem)) {
        GlobalFree(hMem);
        CloseClipboard();
        return false;
    }
    CloseClipboard();
    return true;
}

void TextInjector::RestoreClipboardText(HWND owner, const ClipboardSnapshot& snap) {
    if (snap.hadUnicodeText) {
        WriteClipboardText(owner, snap.text);
    } else if (OpenClipboardWithRetry(owner)) {
        EmptyClipboard();
        CloseClipboard();
    }
}

bool TextInjector::CopySelection(HWND owner, std::wstring& outSelected, ClipboardSnapshot& outBackup, DWORD timeoutMs) {
    outSelected.clear();
    outBackup = SnapshotClipboardText(owner);

    const DWORD seqBefore = GetClipboardSequenceNumber();
    ReleaseModifiersCleanly();
    SendKeyComboCtrl('C');

    const ULONGLONG start = GetTickCount64();
    bool changed = false;
    while (GetTickCount64() - start < timeoutMs) {
        if (GetClipboardSequenceNumber() != seqBefore) {
            changed = true;
            break;
        }
        Sleep(10);
    }

    if (!changed) {
        return false;
    }

    // Small settle delay for slow electron/browser clipboard writes
    Sleep(10);
    const ClipboardSnapshot copied = SnapshotClipboardText(owner);
    if (!copied.hadUnicodeText || copied.text.empty()) {
        return false;
    }

    outSelected = copied.text;
    return true;
}

bool TextInjector::PasteReplacement(HWND owner, std::wstring_view replacement) {
    if (!WriteClipboardText(owner, replacement)) {
        return false;
    }
    ReleaseModifiersCleanly();
    SendKeyComboCtrl('V');
    return true;
}

} // namespace ftg::input
