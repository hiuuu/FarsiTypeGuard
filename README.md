# FarsiTypeGuard

Ultra-lightweight, memory-resident Windows 10/11 utility (`C++20`, native Win32 + Direct2D + DirectWrite, zero external runtimes) that protects Persian/English typing with zero focus theft, a universal caret language pill, typing-start micro-audio cues, ergonomic `Caps Lock` hotkeys, and ligature-aware `FA ↔ EN` layout conversion.

![Windows 10/11](https://img.shields.io/badge/Windows-10%20%2F%2011-0ea5e9?style=flat-square)
![C++20 Native](https://img.shields.io/badge/C%2B%2B20-Win32%20%2B%20Direct2D-10b981?style=flat-square)
![Single Exe](https://img.shields.io/badge/Portable%20EXE-%3C%201%20MB-6366f1?style=flat-square)
![Idle RAM](https://img.shields.io/badge/Idle%20RAM-%3C%206%20MB-14b8a6?style=flat-square)
![MIT License](https://img.shields.io/badge/License-MIT-f59e0b?style=flat-square)

---

## Download

Get the latest portable release (single standalone `.exe` + `.zip` + `SHA256SUMS.txt`, zero installers or runtime dependencies):

**[Download Latest Release (`v1.0.0`)](https://github.com/hiuuu/FarsiTypeGuard/releases/latest)**

---

## Key Features

- **Zero-Focus-Stealing Persian Unicode Character Palette (`WS_EX_NOACTIVATE`):**
  Floating dark-mode Direct2D/DirectWrite popup positioned near the active text caret with **20 essential controls & characters**:
  - **Spacing & Structure:** ZWNJ / نیم‌فاصله (`U+200C`), Kashida (`ـ`, `U+0640`), RLM (`U+200F`), Open/Close Guillemets (`«`, `»`), Smart Wrap (`«...»` — wraps selection or inserts `«»` and moves caret inside), Em Dash (`—`, `U+2014`), Ellipsis (`…`, `U+2026`).
  - **Combining Diacritics & Hamza (over dotted circle `◌`):** Fathe (`◌َ`), Kasre (`◌ِ`), Zamme (`◌ُ`), Tanvin Nasb (`◌ً`), Tashdid (`◌ّ`), Sokoon (`◌ْ`), High Hamza (`◌ٔ`), Heh+Hamza (`هٔ`, `U+06C0`), Superscript Alef (`◌ٰ`).
  - **Persian Numerals & Punctuation:** Decimal Separator (`٫`, `U+066B`), Thousands Separator (`٬`, `U+066C`), Percent (`٪`, `U+066A`).
  - **Inline Actions & Navigation:** `FA ↔ EN` Convert Selection button, Donate (`♥`), Help (`?` / `F1`), `Pin` (supports non-activating drag), `✕` (`Esc`), and a 1-line active shortcut hint bar.
- **4-Tier Universal Caret Indicator (`فا` / `EN`):**
  - Accurately detects active input language for both Win32 windows and UWP apps (`ApplicationFrameHost.exe` → `Windows.UI.Core.CoreWindow`).
  - Distinguishes **Persian Standard (`KBDFAR.DLL` / `00050429`)** vs **Persian Legacy (`KBDFA.DLL` / `00000429`)**.
  - Cascading DPI-aware caret resolver: `GetGUIThreadInfo` → UI Automation (STA worker thread with strict timeout) → MSAA `OBJID_CARET` → Last-click anchor / Cursor fallback.
- **Typing-Start-Only Micro-Audio Cue:**
  - Synthesizes soft 30 ms `waveOut` chimes with a smooth 5 ms raised-cosine fade-in/out envelope (zero external audio files).
  - **Quiet on window/field focus changes (`audioOnFocusChange: false` by default):** Switching windows or clicking fields shows the silent Caret Pill and arms the cue, playing a gentle chime **only on your first real printable keystroke** (or after exceeding `typingIdleThresholdMs`, default `5000 ms`).
- **Ligature-Aware Layout Converter (`FA ↔ EN`):**
  - Greedy longest-match tokenizer combining runtime `ToUnicodeEx` keyboard introspection with verified static tables for both Persian Standard (`00050429`) and Persian Legacy (`00000429`).
  - Properly handles Windows Persian Legacy `Shift+R` 4-character `ريال` (`\u0631\u064A\u0627\u0644`), `﷼` (`\uFDFC`), and optional normalized `ریال` (`\u0631\u06CC\u0627\u0644`) → `R`.
- **Ergonomic `Caps Lock` Family + Tap-Only `Right Ctrl` Hotkeys:**
  - Zero IDE conflicts and zero menu-bar focus theft (`0xE8` menu-mask key on `Alt + Caps Lock`).
- **Interactive At-Logon Startup Manager:**
  - Registers a Windows Scheduled Task (`\FarsiTypeGuard`, optional `TASK_RUNLEVEL_HIGHEST` so hotkeys/overlays work over elevated windows) with automatic fallback to `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`.
- **On-Demand `HelpWindow` & Extensible Spell-Check Hook:**
  - Built-in dark-mode Help, Shortcuts, Donate & MIT License window releases all Direct2D/DirectWrite/HWND resources on close for `< 6 MB` idle RAM.
  - Exposes `ISpellCheckEngine` (`src/plugins/ISpellCheckEngine.h`) for future Hunspell/lexicon integration.

---

## Default Hotkeys

| Action | Default Hotkey | Config Key |
|---|---|---|
| Switch Language (`FA ↔ EN`) | `Caps Lock` (Tap) | `capsLockSwitchEnabled` |
| Real Windows Caps Lock | `Shift + Caps Lock` | `capsLockSwitchEnabled` |
| Toggle Character Palette | `Right Ctrl` (Tap `< 350 ms`) / `Alt + Caps Lock` | `rightCtrlTapPalette`, `altCapsPalette`, `paletteHotkey` |
| Convert Selected Text (`FA ↔ EN`) | `Ctrl + Caps Lock` / `Pause` | `ctrlCapsConvert`, `convertHotkey` |
| Open Help & Shortcuts | `?` / `F1` (while Palette is open) | — |
| Open Donate & MIT License | `♥` (Palette) / Tray → **Support / Donate ♥** | — |
| Dismiss Unpinned Palette | `Esc` (or click outside) | — |

---

## Palette Keyboard Mnemonics Cheat-Sheet

| Key | Character / Action | Key | Character / Action |
|---|---|---|---|
| `Space` | نیم‌فاصله / ZWNJ (`U+200C`) | `A` | فتحه (`◌َ`) |
| `K` | کشیده (`ـ`, `U+0640`) | `D` | کسره (`◌ِ`) |
| `M` | RLM (`U+200F`) | `S` | ضمه (`◌ُ`) |
| `[` / `]` | گیومه باز/بسته (`«` / `»`) | `Q` | تنوین نصب (`◌ً`) |
| `W` | پوشش هوشمند (`«...»`) | `F` | تشدید (`◌ّ`) |
| `-` | خط تیره بلند (`—`) | `X` | ساکن (`◌ْ`) |
| `.` | سه‌نقطه (`…`) | `N` / `G` / `R` | همزه (`◌ٔ`) / `هٔ` / الف مقصوره (`◌ٰ`) |
| `1` / `2` / `3` | ممیز (`٫`) / هزارگان (`٬`) / درصد (`٪`) | `Tab` | تبدیل متن انتخاب‌شده (`FA ↔ EN`) |
| `Arrows` + `Enter` | حرکت و درج کاراکتر | `F1` / `Esc` | راهنما / بستن پنل |

See [docs/SHORTCUTS.md](docs/SHORTCUTS.md) for the complete bilingual reference.

---

## Configuration (`%APPDATA%\FarsiTypeGuard\config.json`)

Settings are stored in human-readable JSON and hot-reloaded automatically on save (open quickly via Tray → **Open Settings (config.json)**):

| Key | Default | Description |
|---|---|---|
| `capsLockSwitchEnabled` | `true` | Enables `Caps Lock` tap for `FA ↔ EN` switch and `Shift+Caps Lock` for real Caps Lock |
| `ctrlCapsConvert` | `true` | Enables `Ctrl + Caps Lock` to convert selected text (`FA ↔ EN`) |
| `altCapsPalette` | `true` | Enables `Alt + Caps Lock` to toggle the Character Palette safely |
| `rightCtrlTapPalette` | `true` | Toggles Character Palette on clean `< 350 ms` `Right Ctrl` tap |
| `paletteHotkey` | `""` | Optional custom `RegisterHotKey` chord for Palette (empty by default) |
| `convertHotkey` | `"Pause"` | Secondary `RegisterHotKey` chord for layout conversion |
| `caretIndicatorEnabled` | `true` | Shows floating `فا` / `EN` Caret Pill |
| `caretFadeDelayMs` | `1600` | Hold duration (ms) before the Caret Pill fades out |
| `audioOnTypingStart` | `true` | Plays subtle chime on first printable keystroke after focus change or idle pause |
| `audioOnFocusChange` | `false` | Plays audio immediately on window/field focus changes |
| `audioOnLanguageSwitch` | `false` | Plays audio immediately when switching language |
| `typingIdleThresholdMs` | `5000` | Idle gap (ms) after which the next printable key triggers the typing-start cue |
| `audioVolume` | `0.25` | Audio cue volume (`0.0` – `1.0`) |
| `layoutMode` | `"Auto"` | `"Auto"` \| `"Standard"` (`00050429`) \| `"Legacy"` (`00000429`) |
| `convertNormalizedRialToR` | `true` | Maps normalized Persian-Yeh `ریال` to `R` in Legacy `FA → EN` conversion |
| `autoSwitchLayoutAfterConvert` | `true` | Switches keyboard layout to match converted text direction |
| `autoHidePaletteOnInsert` | `true` | Closes unpinned Character Palette after inserting a character |
| `runElevatedStartupTask` | `true` | Requests highest run level for the Windows At-Logon Scheduled Task |
| `hasSeenHelp` | `false` | Shows `HelpWindow` once on first run, then sets `true` |

---

## معرفی کوتاه (فارسی)

**FarsiTypeGuard** یک ابزار بسیار سبک، رایگان و متن‌باز (زیر ۶ مگابایت رم، بدون نیاز به پیش‌نیاز اضافه) برای ویندوز ۱۰ و ۱۱ است که مشکل اشتباه‌تایپ کردن فارسی/انگلیسی و درج نیم‌فاصله و علائم استاندارد فارسی را برطرف می‌کند:

- **تغییر زبان سریع با `Caps Lock`:** بدون روشن شدن چراغ Caps Lock و بدون پرش فوکوس (`Shift + Caps Lock` برای Caps Lock واقعی).
- **پنل کاراکترهای فارسی بدون گرفتن فوکوس (`Right Ctrl` یا `Alt + Caps Lock`):** درج فوری نیم‌فاصله (`Space`)، کشیده (`K`)، گیومه هوشمند (`W`)، اعراب، ممیز و جداکننده هزارگان فارسی.
- **تبدیل هوشمند متن اشتباه‌تایپ‌شده (`Ctrl + Caps Lock` یا `Pause`):** تبدیل دوطرفه `FA ↔ EN` با پشتیبانی کامل از کیبورد استاندارد و قدیمی ویندوز (شامل تبدیل `Shift+R ← ريال`).
- **نشانگر زبان کنار مکان‌نما (`فا` / `EN`) + بوق ملایم فقط هنگام شروع تایپ:** هنگام جابه‌جایی بین پنجره‌ها یا کلیک روی فیلدها بوق آزاردهنده نمی‌زند و فقط روی اولین کلید واقعی تایپ صدای بسیار ملایمی پخش می‌کند.

---

## Building from Source (MSVC / CMake)

From a Visual Studio 2022/2026 **x64 Native Tools Command Prompt** (or after running `vcvars64.bat`):

```bat
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
.\build\ftg_tests.exe
```

Targets compile cleanly with `/W4 /WX` (zero warnings) and static runtime (`/MT`). See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for module details and spell-checker plugin integration (`ISpellCheckEngine`).

---

## Support & Crypto Donations

All tools by **The 25-Year+ Dev** are **100% free and open-source**. Support is optional and deeply appreciated:

- **TRON / USDT (TRC-20):** `TF5KYwqDXHGTa7QKPxAS5xtfVjX3dMwQwz`
- **ETH / USDT (ERC-20):** `0x2C88B04f6457B06e01B6Ce8150Ad79b784c9DC08`
- **Donate Page:** [hiuuu.github.io/#donate](https://hiuuu.github.io/#donate)

---

## Author & Links

**Hamed Zandieh — The 25-Year+ Dev**
- Website: [https://hiuuu.github.io](https://hiuuu.github.io)
- GitHub: [https://github.com/hiuuu/FarsiTypeGuard](https://github.com/hiuuu/FarsiTypeGuard)
- YouTube: [https://youtube.com/@25plusdev](https://youtube.com/@25plusdev)
- Telegram: [https://t.me/the25plusdev](https://t.me/the25plusdev)
- Aparat: [https://aparat.com/25plusdev](https://aparat.com/25plusdev)
- Email: `hamed.zandieh@gmail.com`

---

## License

Released under the [MIT License](LICENSE).
