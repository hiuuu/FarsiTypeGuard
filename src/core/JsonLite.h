#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <variant>

namespace ftg::core {

/// Minimal UTF-8 JSON value (null, bool, int64, double, string, object) for config.json.
struct JsonValue {
    using Object = std::map<std::string, JsonValue, std::less<>>;
    using Storage = std::variant<std::nullptr_t, bool, int64_t, double, std::string, Object>;

    Storage data{nullptr};

    [[nodiscard]] bool IsObject() const noexcept { return std::holds_alternative<Object>(data); }
    [[nodiscard]] bool IsBool() const noexcept { return std::holds_alternative<bool>(data); }
    [[nodiscard]] bool IsInt() const noexcept { return std::holds_alternative<int64_t>(data); }
    [[nodiscard]] bool IsDouble() const noexcept { return std::holds_alternative<double>(data); }
    [[nodiscard]] bool IsString() const noexcept { return std::holds_alternative<std::string>(data); }

    [[nodiscard]] const Object* AsObject() const noexcept { return std::get_if<Object>(&data); }
    [[nodiscard]] Object* AsObjectMut() noexcept { return std::get_if<Object>(&data); }

    [[nodiscard]] bool HasKey(std::string_view key) const noexcept;
    [[nodiscard]] bool GetBool(std::string_view key, bool fallback) const noexcept;
    [[nodiscard]] int GetInt(std::string_view key, int fallback) const noexcept;
    [[nodiscard]] double GetDouble(std::string_view key, double fallback) const noexcept;
    [[nodiscard]] std::string GetString(std::string_view key, std::string_view fallback) const;
};

[[nodiscard]] bool ParseJson(std::string_view text, JsonValue& outRoot);
[[nodiscard]] std::string SerializeJsonObject(const JsonValue::Object& obj);

} // namespace ftg::core
