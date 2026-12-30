#include "convert/LayoutTables.h"
#include <algorithm>
#include <array>
#include <unordered_map>

namespace ftg::convert {

namespace {

void AddBidirectional(
    LayoutMappingTable& table,
    std::wstring enSeq,
    std::wstring faSeq,
    bool addToEnToFa = true,
    bool addToFaToEn = true) {
    if (enSeq.empty() || faSeq.empty()) return;
    if (addToEnToFa) {
        table.enToFa.push_back({enSeq, faSeq});
    }
    if (addToFaToEn) {
        table.faToEn.push_back({std::move(enSeq), std::move(faSeq)});
    }
}

void SortLongestFirst(std::vector<KeyMappingEntry>& entries, bool keyIsEn) {
    // Stable sort by descending token length so multi-char ligatures always match first.
    std::stable_sort(entries.begin(), entries.end(), [keyIsEn](const KeyMappingEntry& a, const KeyMappingEntry& b) {
        const size_t la = keyIsEn ? a.enSeq.size() : a.faSeq.size();
        const size_t lb = keyIsEn ? b.enSeq.size() : b.faSeq.size();
        return la > lb;
    });
}

void DeduplicateLongestFirst(std::vector<KeyMappingEntry>& entries, bool keyIsEn) {
    SortLongestFirst(entries, keyIsEn);
    std::vector<KeyMappingEntry> deduped;
    deduped.reserve(entries.size());
    std::unordered_map<std::wstring, size_t> seen;
    for (auto& e : entries) {
        const std::wstring& key = keyIsEn ? e.enSeq : e.faSeq;
        if (seen.find(key) == seen.end()) {
            seen.emplace(key, deduped.size());
            deduped.push_back(std::move(e));
        }
    }
    entries = std::move(deduped);
}

void AddLegacyRialLigatureRules(LayoutMappingTable& table, bool convertNormalizedRialToR) {
    // 1. Always match 4-char Legacy Shift+R output: \u0631\u064A\u0627\u0644 (ريال with Arabic Yeh) -> "R"
    AddBidirectional(table, L"R", L"\u0631\u064A\u0627\u0644", false, true);
    // 2. Always match single Rial Sign U+FDFC -> "R"
    AddBidirectional(table, L"R", L"\uFDFC", false, true);
    // 3. Optionally match Persian-Yeh normalized variant \u0631\u06CC\u0627\u0644 (ریال) -> "R"
    if (convertNormalizedRialToR) {
        AddBidirectional(table, L"R", L"\u0631\u06CC\u0627\u0644", false, true);
    }
}

void AddCommonAlphaBase(LayoutMappingTable& table) {
    // Top row Q-P, [ ]
    AddBidirectional(table, L"q", L"\u0636"); // ض
    AddBidirectional(table, L"w", L"\u0635"); // ص
    AddBidirectional(table, L"e", L"\u062B"); // ث
    AddBidirectional(table, L"r", L"\u0642"); // ق
    AddBidirectional(table, L"t", L"\u0641"); // ف
    AddBidirectional(table, L"y", L"\u063A"); // غ
    AddBidirectional(table, L"u", L"\u0639"); // ع
    AddBidirectional(table, L"i", L"\u0647"); // ه
    AddBidirectional(table, L"o", L"\u062E"); // خ
    AddBidirectional(table, L"p", L"\u062D"); // ح
    AddBidirectional(table, L"[", L"\u062C"); // ج
    AddBidirectional(table, L"]", L"\u0686"); // چ

    // Home row A-L, ; '
    AddBidirectional(table, L"a", L"\u0634"); // ش
    AddBidirectional(table, L"s", L"\u0633"); // س
    AddBidirectional(table, L"d", L"\u06CC"); // ی
    AddBidirectional(table, L"f", L"\u0628"); // ب
    AddBidirectional(table, L"g", L"\u0644"); // ل
    AddBidirectional(table, L"h", L"\u0627"); // ا
    AddBidirectional(table, L"j", L"\u062A"); // ت
    AddBidirectional(table, L"k", L"\u0646"); // ن
    AddBidirectional(table, L"l", L"\u0645"); // م
    AddBidirectional(table, L";", L"\u06A9"); // ک
    AddBidirectional(table, L"'", L"\u06AF"); // گ

    // Bottom row Z-N, , . /
    AddBidirectional(table, L"z", L"\u0638"); // ظ
    AddBidirectional(table, L"x", L"\u0637"); // ط
    AddBidirectional(table, L"c", L"\u0632"); // ز
    AddBidirectional(table, L"v", L"\u0631"); // ر
    AddBidirectional(table, L"b", L"\u0630"); // ذ
    AddBidirectional(table, L"n", L"\u062F"); // د
    AddBidirectional(table, L",", L"\u0648"); // و
}

void PopulatePersianStandardStatic(LayoutMappingTable& table) {
    AddCommonAlphaBase(table);

    // Standard-specific base keys (KBDFAR.DLL / ISIRI 9147)
    AddBidirectional(table, L"m", L"\u067E"); // پ
    AddBidirectional(table, L"\\", L"\\");
    AddBidirectional(table, L".", L".");
    AddBidirectional(table, L"/", L"/");
    AddBidirectional(table, L"-", L"-");
    AddBidirectional(table, L"=", L"=");
    AddBidirectional(table, L"`", L"\u200D"); // ZWJ

    // Number row base -> Persian digits
    AddBidirectional(table, L"1", L"\u06F1"); // ۱
    AddBidirectional(table, L"2", L"\u06F2"); // ۲
    AddBidirectional(table, L"3", L"\u06F3"); // ۳
    AddBidirectional(table, L"4", L"\u06F4"); // ۴
    AddBidirectional(table, L"5", L"\u06F5"); // ۵
    AddBidirectional(table, L"6", L"\u06F6"); // ۶
    AddBidirectional(table, L"7", L"\u06F7"); // ۷
    AddBidirectional(table, L"8", L"\u06F8"); // ۸
    AddBidirectional(table, L"9", L"\u06F9"); // ۹
    AddBidirectional(table, L"0", L"\u06F0"); // ۰

    // Number row shifted
    AddBidirectional(table, L"!", L"!");
    AddBidirectional(table, L"@", L"\u066C"); // ٬
    AddBidirectional(table, L"#", L"\u066B"); // ٫
    AddBidirectional(table, L"$", L"\uFDFC"); // ﷼
    AddBidirectional(table, L"%", L"\u066A"); // ٪
    AddBidirectional(table, L"^", L"\u00D7"); // ×
    AddBidirectional(table, L"&", L"\u060C"); // ،
    AddBidirectional(table, L"*", L"*");
    AddBidirectional(table, L"(", L")");
    AddBidirectional(table, L")", L"(");
    AddBidirectional(table, L"_", L"\u0640"); // ـ
    AddBidirectional(table, L"+", L"+");
    AddBidirectional(table, L"~", L"\u00F7"); // ÷

    // Shifted letters (ISIRI 9147 / KBDFAR.DLL)
    AddBidirectional(table, L"Q", L"\u0652"); // ْ Sukun
    AddBidirectional(table, L"W", L"\u064C"); // ٌ Tanwin Damm
    AddBidirectional(table, L"E", L"\u064D"); // ٍ Tanwin Kasr
    AddBidirectional(table, L"R", L"\u064B"); // ً Tanwin Fath
    AddBidirectional(table, L"T", L"\u064F"); // ُ Damma
    AddBidirectional(table, L"Y", L"\u0650"); // ِ Kasra
    AddBidirectional(table, L"U", L"\u064E"); // َ Fatha
    AddBidirectional(table, L"I", L"\u0651"); // ّ Shadda
    AddBidirectional(table, L"O", L"]");
    AddBidirectional(table, L"P", L"[");
    AddBidirectional(table, L"{", L"}");
    AddBidirectional(table, L"}", L"{");

    AddBidirectional(table, L"A", L"\u0624"); // ؤ
    AddBidirectional(table, L"S", L"\u0626"); // ئ
    AddBidirectional(table, L"D", L"\u064A"); // ي
    AddBidirectional(table, L"F", L"\u0625"); // إ
    AddBidirectional(table, L"G", L"\u0623"); // أ
    AddBidirectional(table, L"H", L"\u0622"); // آ
    AddBidirectional(table, L"J", L"\u0629"); // ة
    AddBidirectional(table, L"K", L"\u00BB"); // »
    AddBidirectional(table, L"L", L"\u00AB"); // «
    AddBidirectional(table, L":", L":");
    AddBidirectional(table, L"\"", L"\u061B"); // ؛

    AddBidirectional(table, L"Z", L"\u0643"); // ك
    AddBidirectional(table, L"X", L"\u0653"); // ٓ Maddah above
    AddBidirectional(table, L"C", L"\u0698"); // ژ
    AddBidirectional(table, L"V", L"\u0670"); // ٰ Dagger alef
    AddBidirectional(table, L"B", L"\u200C"); // ZWNJ
    AddBidirectional(table, L"N", L"\u0654"); // ٔ Hamza above
    AddBidirectional(table, L"M", L"\u0621"); // ء
    AddBidirectional(table, L"<", L">");
    AddBidirectional(table, L">", L"<");
    AddBidirectional(table, L"?", L"\u061F"); // ؟
    AddBidirectional(table, L"|", L"|");
}

void PopulatePersianLegacyStatic(LayoutMappingTable& table, bool convertNormalizedRialToR) {
    AddCommonAlphaBase(table);

    // Legacy-specific base keys (KBDFA.DLL / 00000429)
    AddBidirectional(table, L"m", L"\u0626"); // ئ
    AddBidirectional(table, L"\\", L"\u067E"); // پ
    AddBidirectional(table, L".", L".");
    AddBidirectional(table, L"/", L"/");
    AddBidirectional(table, L"-", L"-");
    AddBidirectional(table, L"=", L"=");
    AddBidirectional(table, L"`", L"\u200D"); // ZWJ

    // Number row base (KBDFA.DLL produces ASCII 1..0; also map Persian digits -> EN for FA->EN resilience)
    AddBidirectional(table, L"1", L"1", true, false);
    AddBidirectional(table, L"2", L"2", true, false);
    AddBidirectional(table, L"3", L"3", true, false);
    AddBidirectional(table, L"4", L"4", true, false);
    AddBidirectional(table, L"5", L"5", true, false);
    AddBidirectional(table, L"6", L"6", true, false);
    AddBidirectional(table, L"7", L"7", true, false);
    AddBidirectional(table, L"8", L"8", true, false);
    AddBidirectional(table, L"9", L"9", true, false);
    AddBidirectional(table, L"0", L"0", true, false);

    // Also allow FA->EN conversion if Persian digits appear in mixed Legacy text
    AddBidirectional(table, L"1", L"\u06F1", false, true);
    AddBidirectional(table, L"2", L"\u06F2", false, true);
    AddBidirectional(table, L"3", L"\u06F3", false, true);
    AddBidirectional(table, L"4", L"\u06F4", false, true);
    AddBidirectional(table, L"5", L"\u06F5", false, true);
    AddBidirectional(table, L"6", L"\u06F6", false, true);
    AddBidirectional(table, L"7", L"\u06F7", false, true);
    AddBidirectional(table, L"8", L"\u06F8", false, true);
    AddBidirectional(table, L"9", L"\u06F9", false, true);
    AddBidirectional(table, L"0", L"\u06F0", false, true);

    // Number row shifted (KBDFA.DLL)
    AddBidirectional(table, L"!", L"!");
    AddBidirectional(table, L"@", L"\u066C"); // ٬
    AddBidirectional(table, L"#", L"\u066B"); // ٫
    AddBidirectional(table, L"$", L"\u0631\u064A\u0627\u0644", true, false);
    AddBidirectional(table, L"%", L"\u066A"); // ٪
    AddBidirectional(table, L"^", L"\u00D7"); // ×
    AddBidirectional(table, L"&", L"\u060C", false, false);
    AddBidirectional(table, L"*", L"*");
    AddBidirectional(table, L"(", L")");
    AddBidirectional(table, L")", L"(");
    AddBidirectional(table, L"_", L"\u0640", false, false);
    AddBidirectional(table, L"+", L"+");
    AddBidirectional(table, L"~", L"\u00F7"); // ÷

    // Explicit Shift+R / Rial ligature rules (added BEFORE single-char rules)
    AddLegacyRialLigatureRules(table, convertNormalizedRialToR);
    // For EN -> FA on Legacy, 'R' produces the 4-char KBDFA.DLL Shift+R sequence ريال
    AddBidirectional(table, L"R", L"\u0631\u064A\u0627\u0644", true, false);

    // Shifted letters (KBDFA.DLL)
    AddBidirectional(table, L"Q", L"\u064B"); // ً
    AddBidirectional(table, L"W", L"\u064C"); // ٌ
    AddBidirectional(table, L"E", L"\u064D"); // ٍ
    // R handled above
    AddBidirectional(table, L"T", L"\u060C"); // ،
    AddBidirectional(table, L"Y", L"\u061B"); // ؛
    AddBidirectional(table, L"U", L",");
    AddBidirectional(table, L"I", L"]");
    AddBidirectional(table, L"O", L"[");
    AddBidirectional(table, L"P", L"\\");
    AddBidirectional(table, L"{", L"}");
    AddBidirectional(table, L"}", L"{");

    AddBidirectional(table, L"A", L"\u064E"); // َ
    AddBidirectional(table, L"S", L"\u064F"); // ُ
    AddBidirectional(table, L"D", L"\u0650"); // ِ
    AddBidirectional(table, L"F", L"\u0651"); // ّ
    AddBidirectional(table, L"G", L"\u06C0"); // ۀ
    AddBidirectional(table, L"H", L"\u0622"); // آ
    AddBidirectional(table, L"J", L"\u0640"); // ـ
    AddBidirectional(table, L"K", L"\u00AB"); // «
    AddBidirectional(table, L"L", L"\u00BB"); // »
    AddBidirectional(table, L":", L":");
    AddBidirectional(table, L"\"", L"\"");

    AddBidirectional(table, L"Z", L"\u0629"); // ة
    AddBidirectional(table, L"X", L"\u064A"); // ي (Arabic Yeh)
    AddBidirectional(table, L"C", L"\u0698"); // ژ
    AddBidirectional(table, L"V", L"\u0624"); // ؤ
    AddBidirectional(table, L"B", L"\u0625"); // إ
    AddBidirectional(table, L"N", L"\u0623"); // أ
    AddBidirectional(table, L"M", L"\u0621"); // ء
    AddBidirectional(table, L"<", L">");
    AddBidirectional(table, L">", L"<");
    AddBidirectional(table, L"?", L"\u061F"); // ؟
    AddBidirectional(table, L"|", L"|");
}

std::wstring ProbeToUnicode(HKL hkl, UINT scanCode, bool shifted) {
    if (!hkl) return {};
    const UINT vk = MapVirtualKeyExW(scanCode, MAPVK_VSC_TO_VK_EX, hkl);
    if (vk == 0) return {};

    BYTE keyState[256]{};
    if (shifted) {
        keyState[VK_SHIFT] = 0x80;
    }

    wchar_t buf[16]{};
    // Flag 0x4 (Win10 1607+) avoids mutating dead-key state inside kernel buffer.
    int rc = ToUnicodeEx(vk, scanCode, keyState, buf, 16, 0x4, hkl);
    if (rc < 0) {
        // Clear dead key if OS build ignored flag 0x4
        wchar_t dummy[16]{};
        BYTE empty[256]{};
        ToUnicodeEx(VK_SPACE, 0x39, empty, dummy, 16, 0, hkl);
        return {};
    }
    if (rc == 0) return {};
    std::wstring out(buf, static_cast<size_t>(rc));
    // Ignore control chars (< 0x20)
    if (out.size() == 1 && out[0] < 0x20) return {};
    return out;
}

} // namespace

LayoutMappingTable BuildStaticLayoutTable(
    PersianLayoutVariant variant,
    bool convertNormalizedRialToR) {
    LayoutMappingTable table;
    table.variant = (variant == PersianLayoutVariant::Legacy)
        ? PersianLayoutVariant::Legacy
        : PersianLayoutVariant::Standard;

    if (table.variant == PersianLayoutVariant::Legacy) {
        PopulatePersianLegacyStatic(table, convertNormalizedRialToR);
    } else {
        PopulatePersianStandardStatic(table);
    }

    DeduplicateLongestFirst(table.enToFa, true);
    DeduplicateLongestFirst(table.faToEn, false);
    return table;
}

LayoutMappingTable BuildDynamicLayoutTable(
    HKL enHkl,
    HKL faHkl,
    PersianLayoutVariant variantHint,
    bool convertNormalizedRialToR) {
    if (!enHkl || !faHkl) {
        return BuildStaticLayoutTable(variantHint, convertNormalizedRialToR);
    }

    // Physical AT/ANSI scan codes for number row, QWERTY rows, punctuation, ISO-102
    constexpr std::array<UINT, 48> kScanCodes = {
        0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D,
        0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
        0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x29,
        0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x56
    };

    LayoutMappingTable table;
    table.variant = variantHint;

    // Infer variant from Shift+R and M if unknown
    if (table.variant == PersianLayoutVariant::Unknown) {
        const std::wstring shiftR = ProbeToUnicode(faHkl, 0x13, true);
        const std::wstring keyM = ProbeToUnicode(faHkl, 0x32, false);
        if (shiftR == L"\u0631\u064A\u0627\u0644" || keyM == L"\u0626") {
            table.variant = PersianLayoutVariant::Legacy;
        } else {
            table.variant = PersianLayoutVariant::Standard;
        }
    }

    // Layer explicit Rial ligature rules first for Legacy so they take priority in faToEn
    if (table.variant == PersianLayoutVariant::Legacy) {
        AddLegacyRialLigatureRules(table, convertNormalizedRialToR);
    }

    for (const UINT sc : kScanCodes) {
        for (const bool shifted : {false, true}) {
            const std::wstring en = ProbeToUnicode(enHkl, sc, shifted);
            const std::wstring fa = ProbeToUnicode(faHkl, sc, shifted);
            if (!en.empty() && !fa.empty()) {
                // Avoid adding identical ASCII digits/punctuation to faToEn when they would shadow
                // needed entries, or allow harmless identity except where ambiguous.
                AddBidirectional(table, en, fa, true, true);
            }
        }
    }

    // Merge static fallback entries for any unprobed keys (e.g., Persian digits in FA->EN on Legacy)
    const LayoutMappingTable staticTable = BuildStaticLayoutTable(table.variant, convertNormalizedRialToR);
    for (const auto& e : staticTable.enToFa) {
        AddBidirectional(table, e.enSeq, e.faSeq, true, false);
    }
    for (const auto& e : staticTable.faToEn) {
        AddBidirectional(table, e.enSeq, e.faSeq, false, true);
    }

    DeduplicateLongestFirst(table.enToFa, true);
    DeduplicateLongestFirst(table.faToEn, false);
    return table;
}

} // namespace ftg::convert
