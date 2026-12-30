#pragma once

#include "core/Types.h"
#include <string>
#include <utility>
#include <vector>

namespace ftg::convert {

struct KeyMappingEntry {
    std::wstring enSeq;
    std::wstring faSeq;
};

struct LayoutMappingTable {
    PersianLayoutVariant variant = PersianLayoutVariant::Standard;
    std::vector<KeyMappingEntry> enToFa;
    std::vector<KeyMappingEntry> faToEn;
};

/// Returns the verified static bidirectional mapping table for Windows Persian Standard
/// (KBDFAR.DLL / ISIRI 9147 / KLID 00050429) or Persian Legacy (KBDFA.DLL / KLID 00000429).
[[nodiscard]] LayoutMappingTable BuildStaticLayoutTable(
    PersianLayoutVariant variant,
    bool convertNormalizedRialToR = true);

/// Dynamically probes physical scan codes (Base and Shift states) via Win32 ToUnicodeEx
/// against the given English and Persian HKLs, capturing 1-to-N ligatures automatically
/// and layering explicit Rial ligature rules for Persian Legacy.
[[nodiscard]] LayoutMappingTable BuildDynamicLayoutTable(
    HKL enHkl,
    HKL faHkl,
    PersianLayoutVariant variantHint,
    bool convertNormalizedRialToR = true);

} // namespace ftg::convert
