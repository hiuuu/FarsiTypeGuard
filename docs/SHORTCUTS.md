# FarsiTypeGuard Shortcuts & Unicode Reference

Bilingual (English / فارسی) cheat-sheet for global hotkeys and Character Palette mnemonics.

---

## 1. Global Shortcuts / میانبرهای سراسری

| Action / عملکرد | Default Shortcut / میانبر پیش‌فرض | Config Key | Notes / توضیحات |
|---|---|---|---|
| Switch Language (`FA ↔ EN`) / تغییر زبان | `Caps Lock` | `capsLockSwitchEnabled` | Swallows Caps Lock LED/state; switches Win32 & UWP `CoreWindow`. |
| Real Windows Caps Lock / قفل حروف بزرگ | `Shift + Caps Lock` | `capsLockSwitchEnabled` | Cleanly toggles real Windows Caps Lock state. |
| Toggle Character Palette / باز و بسته کردن پنل کاراکتر | `Right Ctrl` (Tap `< 350 ms`) or `Alt + Caps Lock` | `rightCtrlTapPalette`, `altCapsPalette` | `Right Ctrl` works normally in combos (e.g. `Right Ctrl + C`); `Alt + Caps` masks menu-bar focus. |
| Convert Selected Text (`FA ↔ EN`) / تبدیل متن انتخاب‌شده | `Ctrl + Caps Lock` or `Pause` | `ctrlCapsConvert`, `convertHotkey` | Converts wrong-layout selection and optionally switches layout. |
| Custom Fallback Hotkeys | Empty / `"Pause"` | `paletteHotkey`, `convertHotkey` | Optional `RegisterHotKey` chords in `%APPDATA%\FarsiTypeGuard\config.json`. |

---

## 2. Character Palette Instant Mnemonics / کلیدهای فوری پنل کاراکتر

Press any key below while the Character Palette is visible (zero mouse required):

### Row 1 — Spacing & Structure / فاصله‌گذاری و ساختار

| Key | Symbol | Unicode | Name (EN) | نام (FA) |
|---|---|---|---|---|
| `Space` | `‌` | `U+200C` | Zero-Width Non-Joiner (ZWNJ) | نیم‌فاصله |
| `K` | `ـ` | `U+0640` | Arabic Tatweel / Kashida | کشیده |
| `M` | `‏` | `U+200F` | Right-to-Left Mark (RLM) | نشانگر راست‌به‌چپ |
| `[` | `«` | `U+00AB` | Left Guillemet | گیومه باز |
| `]` | `»` | `U+00BB` | Right Guillemet | گیومه بسته |
| `W` | `«...»` | `U+00AB`+`U+00BB` | Smart Wrap Selection (or insert `«»` & step inside) | گیومه‌گذاری هوشمند متن |
| `-` | `—` | `U+2014` | Em Dash | خط تیره بلند |
| `.` | `…` | `U+2026` | Horizontal Ellipsis | سه‌نقطه یکپارچه |

### Row 2 — Diacritics & Hamza / اعراب و همزه

| Key | Symbol | Unicode | Name (EN) | نام (FA) |
|---|---|---|---|---|
| `A` | `◌َ` | `U+064E` | Fatha | فتحه (زبر) |
| `D` | `◌ِ` | `U+0650` | Kasra | کسره (زیر) |
| `S` | `◌ُ` | `U+064F` | Damma | ضمه (پیش) |
| `Q` | `◌ً` | `U+064B` | Fathatan | تنوین نصب |
| `F` | `◌ّ` | `U+0651` | Shadda | تشدید |
| `X` | `◌ْ` | `U+0652` | Sukun | ساکن (سکون) |
| `N` | `◌ٔ` | `U+0654` | Hamza Above | همزه کوچک بالا (`هٔ`) |
| `G` | `ۀ` | `U+06C0` | Heh with Yeh/Hamza Above | هـ با همزه سرهم |
| `R` | `◌ٰ` | `U+0670` | Superscript Alef | الف مقصوره / کوتاه |

### Row 3 & Controls — Numerals & Actions / اعداد و کنترل‌ها

| Key | Symbol / Action | Unicode | Name (EN) | نام (FA) |
|---|---|---|---|---|
| `1` | `٫` | `U+066B` | Arabic Decimal Separator | ممیز اعشار فارسی |
| `2` | `٬` | `U+066C` | Arabic Thousands Separator | جداکننده هزارگان |
| `3` | `٪` | `U+066A` | Arabic Percent Sign | درصد فارسی |
| `Tab` | `FA ↔ EN` | — | Convert Selected Text | تبدیل متن انتخاب‌شده |
| `Arrows` + `Enter` | Navigate & Insert | — | Move selection & trigger button | انتخاب و درج با صفحه‌کلید |
| `F1` / `?` | Help & Shortcuts | — | Open HelpWindow | راهنما و میانبرها |
| `♥` | Donate & License | — | Open Support & MIT License tab | حمایت از توسعه |
| `Esc` | Close | — | Dismiss Palette | بستن پنل |
