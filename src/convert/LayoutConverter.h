#pragma once

#include "convert/LayoutTables.h"
#include <string>
#include <string_view>

namespace ftg::convert {

enum class ConvertDirection {
    Auto = 0,
    EnToFa,
    FaToEn
};

struct ConvertResult {
    std::wstring text;
    ConvertDirection appliedDirection = ConvertDirection::Auto;
};

/// Ligature-aware bidirectional EN <-> FA layout converter using a greedy longest-match tokenizer.
class LayoutConverter {
public:
    explicit LayoutConverter(
        PersianLayoutVariant variant = PersianLayoutVariant::Standard,
        bool convertNormalizedRialToR = true);

    explicit LayoutConverter(LayoutMappingTable table);

    void ConfigureStatic(PersianLayoutVariant variant, bool convertNormalizedRialToR = true);
    void ConfigureDynamic(
        HKL enHkl,
        HKL faHkl,
        PersianLayoutVariant variantHint,
        bool convertNormalizedRialToR = true);

    [[nodiscard]] PersianLayoutVariant Variant() const noexcept { return m_table.variant; }
    [[nodiscard]] const LayoutMappingTable& Table() const noexcept { return m_table; }

    [[nodiscard]] std::wstring ConvertEnToFa(std::wstring_view input) const;
    [[nodiscard]] std::wstring ConvertFaToEn(std::wstring_view input) const;
    [[nodiscard]] ConvertResult ConvertAuto(std::wstring_view input) const;

    /// Returns ConvertDirection::FaToEn if Persian/Arabic script dominates, else EnToFa.
    [[nodiscard]] static ConvertDirection DetectDominantDirection(std::wstring_view input) noexcept;

private:
    [[nodiscard]] static std::wstring TranslateGreedy(
        std::wstring_view input,
        const std::vector<KeyMappingEntry>& rules,
        bool keyIsEn);

    LayoutMappingTable m_table;
};

} // namespace ftg::convert
