#pragma once

#include <windows.h>
#include <string>
#include <string_view>

namespace ftg::input {

struct ClipboardSnapshot {
    bool hadUnicodeText = false;
    std::wstring text;
};

class TextInjector {
public:
    /// Verifies that expectedTargetFg is still the foreground window; restores it cleanly if cleared.
    static void EnsureForegroundTarget(HWND expectedTargetFg, HWND paletteHwnd = nullptr);

    /// Sends arbitrary UTF-16 text directly at the active caret via SendInput(KEYEVENTF_UNICODE).
    static bool SendUnicodeText(std::wstring_view text);

    /// Sends N left-arrow keypresses (e.g., to place caret inside «»).
    static void SendLeftArrows(int count);

    /// Releases any physically pressed modifier keys cleanly before synthesizing Ctrl+C / Ctrl+V.
    static void ReleaseModifiersCleanly();

    /// Reads CF_UNICODETEXT from clipboard if present.
    static ClipboardSnapshot SnapshotClipboardText(HWND owner);

    /// Writes CF_UNICODETEXT to clipboard.
    static bool WriteClipboardText(HWND owner, std::wstring_view text);

    /// Restores previously snapshotted clipboard text (or clears if none).
    static void RestoreClipboardText(HWND owner, const ClipboardSnapshot& snap);

    /// Copies currently selected text using Ctrl+C and waits up to timeoutMs for sequence change.
    static bool CopySelection(HWND owner, std::wstring& outSelected, ClipboardSnapshot& outBackup, DWORD timeoutMs = 150);

    /// Writes replacement text to clipboard and triggers Ctrl+V. Caller should restore clipboard after ~200ms.
    static bool PasteReplacement(HWND owner, std::wstring_view replacement);
};

} // namespace ftg::input
