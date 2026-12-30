#include "convert/LayoutConverter.h"

namespace ftg::convert {

namespace {

bool IsPersianOrArabicChar(wchar_t ch) noexcept {
    return (ch >= 0x0600 && ch <= 0x06FF) ||
           (ch >= 0x0750 && ch <= 0x077F) ||
           (ch >= 0xFB50 && ch <= 0xFDFF) ||
           (ch >= 0xFE70 && ch <= 0xFEFF) ||
           ch == 0x200C || ch == 0x200D;
}

bool IsAsciiLetter(wchar_t ch) noexcept {
    return (ch >= L'A' && ch <= L'Z') || (ch >= L'a' && ch <= L'z');
}

} // namespace

LayoutConverter::LayoutConverter(PersianLayoutVariant variant, bool convertNormalizedRialToR)
    : m_table(BuildStaticLayoutTable(variant, convertNormalizedRialToR)) {}

LayoutConverter::LayoutConverter(LayoutMappingTable table)
    : m_table(std::move(table)) {}

void LayoutConverter::ConfigureStatic(PersianLayoutVariant variant, bool convertNormalizedRialToR) {
    m_table = BuildStaticLayoutTable(variant, convertNormalizedRialToR);
}

void LayoutConverter::ConfigureDynamic(
    HKL enHkl,
    HKL faHkl,
    PersianLayoutVariant variantHint,
    bool convertNormalizedRialToR) {
    m_table = BuildDynamicLayoutTable(enHkl, faHkl, variantHint, convertNormalizedRialToR);
}

std::wstring LayoutConverter::TranslateGreedy(
    std::wstring_view input,
    const std::vector<KeyMappingEntry>& rules,
    bool keyIsEn) {
    std::wstring out;
    out.reserve(input.size());

    size_t pos = 0;
    while (pos < input.size()) {
        bool matched = false;
        const std::wstring_view remaining = input.substr(pos);

        // Rules are pre-sorted by descending key length, so first prefix match is longest match.
        for (const auto& rule : rules) {
            const std::wstring& key = keyIsEn ? rule.enSeq : rule.faSeq;
            if (key.size() <= remaining.size() && remaining.starts_with(key)) {
                out.append(keyIsEn ? rule.faSeq : rule.enSeq);
                pos += key.size();
                matched = true;
                break;
            }
        }

        if (!matched) {
            out.push_back(input[pos]);
            ++pos;
        }
    }

    return out;
}

std::wstring LayoutConverter::ConvertEnToFa(std::wstring_view input) const {
    return TranslateGreedy(input, m_table.enToFa, true);
}

std::wstring LayoutConverter::ConvertFaToEn(std::wstring_view input) const {
    return TranslateGreedy(input, m_table.faToEn, false);
}

ConvertDirection LayoutConverter::DetectDominantDirection(std::wstring_view input) noexcept {
    size_t faCount = 0;
    size_t enCount = 0;
    for (wchar_t ch : input) {
        if (IsPersianOrArabicChar(ch)) {
            ++faCount;
        } else if (IsAsciiLetter(ch)) {
            ++enCount;
        }
    }
    if (faCount > 0 && faCount >= enCount) {
        return ConvertDirection::FaToEn;
    }
    return ConvertDirection::EnToFa;
}

ConvertResult LayoutConverter::ConvertAuto(std::wstring_view input) const {
    ConvertResult res;
    res.appliedDirection = DetectDominantDirection(input);
    if (res.appliedDirection == ConvertDirection::FaToEn) {
        res.text = ConvertFaToEn(input);
    } else {
        res.text = ConvertEnToFa(input);
    }
    return res;
}

} // namespace ftg::convert
