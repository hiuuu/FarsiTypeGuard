# FarsiTypeGuard Architecture

FarsiTypeGuard is written in native **C++20** using Win32, Direct2D, DirectWrite, UI Automation, MSAA, WinEvent hooks, low-level input hooks, and WinMM `waveOut`, statically linked with `/MT` into a single portable executable (`< 1 MB`) with `< 6 MB` idle working set.

---

## Module Layout (`src/`)

| Directory | Files | Responsibility |
|---|---|---|
| `src/core/` | `Types.h`, `StringUtils.*`, `JsonLite.*`, `ConfigManager.*`, `SingleInstance.h` | Shared types, UTF-8/UTF-16 helpers, minimal JSON parser/serializer, zero-polling `FindFirstChangeNotificationW` config hot-reload, single-instance mutex. |
| `src/input/` | `LanguageDetector.*`, `EventMonitor.*`, `HotkeyManager.*`, `TextInjector.*` | Active `HKL` detection (including UWP `CoreWindow`), `WH_KEYBOARD_LL`/`WH_MOUSE_LL`/WinEvent hooks, optional `RegisterHotKey` fallback, clipboard-preserving `Ctrl+C`/`Ctrl+V` & `KEYEVENTF_UNICODE` injection. |
| `src/convert/` | `LayoutTables.*`, `LayoutConverter.*` | Static Standard (`00050429`) & Legacy (`00000429`) layout maps, `ToUnicodeEx` runtime introspection, greedy longest-match `FA ↔ EN` conversion including Legacy `Shift+R -> ريال` ligatures. |
| `src/overlay/` | `CaretResolver.*`, `CaretIndicatorWindow.*`, `AudioCue.*` | 4-tier DPI-aware caret position resolver, layered non-activating Direct2D pill (`فا` / `EN`), in-memory 30 ms `waveOut` synthesizer with 5 ms fade envelope. |
| `src/ui/` | `TrayIcon.*`, `CharacterPaletteWindow.*`, `HelpWindow.*` | System tray badge & dynamic context menu, `WS_EX_NOACTIVATE` Unicode palette, on-demand Help/Shortcuts/Donate/MIT License window. |
| `src/startup/` | `StartupManager.*` | Windows Task Scheduler (`ITaskService`, At-Logon trigger, optional `TASK_RUNLEVEL_HIGHEST`) with fallback to `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`. |
| `src/plugins/` | `ISpellCheckEngine.h` | Extensible interface for plugging in a Persian spell-checker (`NullSpellCheckEngine` by default). |

---

## 4-Tier Cascading Caret Resolver (`CaretResolver`)

When displaying the Caret Pill or anchoring the Character Palette, `CaretResolver::Resolve` tries four tiers in order and clamps the popup within the target monitor's work area (`MonitorFromPoint` / `MONITORINFO::rcWork`):

1. **`GetGUIThreadInfo` (`GUITHREADINFO::hwndCaret` + `rcCaret`):** Fast Win32 caret query mapped to screen coordinates via `MapWindowPoints`.
2. **UI Automation (STA Worker Thread with Timeout):** Dedicated background STA thread (`CoInitializeEx(COINIT_APARTMENTTHREADED)`) initialized once and signaled via Win32 events (`WaitForSingleObject`, `24 ms` default timeout) so hung apps never stall the message loop. Performs a `10 ms` `SendMessageTimeoutW(WM_GETOBJECT)` light accessibility wake for Chromium/Electron (`Chrome_WidgetWin_*` / `Chrome_RenderWidgetHostHWND`) and queries `TextPattern2::GetCaretRange` or `TextPattern::GetSelection`.
3. **MSAA (`AccessibleObjectFromWindow(..., OBJID_CARET)`):** Queries `IAccessible::accLocation`.
4. **Last-Click Anchor → Cursor Fallback:** Uses recent left-click coordinates (`EventMonitor::TryGetLastClickAnchor`) inside the focused window or falls back to `GetCursorPos`.

---

## Zero-Focus-Theft Win32 Mechanics

- **Non-Activating Overlays (`WS_EX_NOACTIVATE` + `MA_NOACTIVATE`):** Both `CaretIndicatorWindow` and `CharacterPaletteWindow` use `WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW`, return `MA_NOACTIVATE` on `WM_MOUSEACTIVATE`, and show via `SetWindowPos(..., SWP_NOACTIVATE | SWP_SHOWWINDOW)`. Dragging a pinned palette updates coordinates manually via `SetWindowPos` rather than `HTCAPTION`.
- **Self-Injection Filtering (`kInjectedExtraInfoMagic`):** All `SendInput` events synthesized by `TextInjector` and `EventMonitor` carry `dwExtraInfo = 0x46544731` (`'FTG1'`), allowing `LowLevelKeyboardProc` to pass them through untouched.
- **Menu-Bar Suppression (`0xE8` Menu-Mask Key):** When `Alt + Caps Lock` toggles the palette, `EventMonitor::SendMenuMaskKey()` injects a tagged unassigned virtual key (`0xE8` down + up) before `Alt` is released so Windows never activates the foreground application's menu bar.
- **Real Caps Lock (`Shift + Caps Lock`):** Temporarily injects `KEYEVENTF_KEYUP` for held `Shift`, sends a tagged hardware-scancode `VK_CAPITAL` press/release, and restores `Shift` state.
- **Tap-Only `Right Ctrl`:** Passes `VK_RCONTROL` through 100% normally; toggles the palette only if released in `< 350 ms` without any intervening key press or mouse click.

---

## On-Demand D2D Lifecycle (`HelpWindow`)

To keep idle memory strictly under 6 MB:
- `HelpWindow::Initialize` stores only lightweight factory pointers and callbacks — **no** `HWND`, `ID2D1HwndRenderTarget`, or `IDWriteTextFormat` is allocated at startup.
- DirectWrite formats, `HWND`, and `ID2D1HwndRenderTarget` are created lazily when `HelpWindow::Show` is called.
- Closing `HelpWindow` (`Close()` / `Esc` / `WM_CLOSE`) calls `DestroyWindow` and `ReleaseResources()`, freeing all GPU render targets, brushes, and text formats immediately.

---

## Extending with a Persian Spell-Checker (`ISpellCheckEngine`)

`src/plugins/ISpellCheckEngine.h` defines the abstract plugin interface:

1. Create a concrete class implementing `ftg::plugins::ISpellCheckEngine` (for example wrapping Hunspell with `fa_IR.aff` / `fa_IR.dic`).
2. Load your engine in `AppState::spellEngine` inside `src/main.cpp` (replacing `ftg::plugins::NullSpellCheckEngine`).
3. Call `spellEngine->InspectWord(word, maxSuggestions)` from conversion or UI extensions without modifying `EventMonitor`, `LanguageDetector`, or `CaretResolver`.
