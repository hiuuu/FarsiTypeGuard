#pragma once

#include <string>
#include <string_view>

namespace ftg::core {

[[nodiscard]] std::string WideToUtf8(std::wstring_view wide);
[[nodiscard]] std::wstring Utf8ToWide(std::string_view utf8);
[[nodiscard]] std::wstring Trim(std::wstring_view s);
[[nodiscard]] std::wstring ToLowerAscii(std::wstring_view s);
[[nodiscard]] std::wstring ToUpperAscii(std::wstring_view s);

} // namespace ftg::core
