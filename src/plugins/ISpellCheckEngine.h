#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace ftg::plugins {

/// Result of checking a single Persian/mixed token.
struct SpellCheckResult {
    bool isCorrect = true;
    std::vector<std::wstring> suggestions;
};

/// Extensible spell-check plugin interface for future Hunspell / Persian lexicon integration.
/// Host components hold a non-owning or shared pointer to ISpellCheckEngine so spell-checking
/// can be plugged in without refactoring core input/conversion/overlay modules.
class ISpellCheckEngine {
public:
    virtual ~ISpellCheckEngine() = default;

    /// Human-readable engine name (e.g., "Hunspell-FA", "NullEngine").
    [[nodiscard]] virtual std::wstring_view Name() const noexcept = 0;

    /// Load dictionary assets from a directory or .dic/.aff pair.
    [[nodiscard]] virtual bool Initialize(const std::wstring& dictionaryPath) = 0;

    /// Returns true when the engine has loaded a dictionary and is ready.
    [[nodiscard]] virtual bool IsReady() const noexcept = 0;

    /// Check whether a single word (UTF-16) is spelled correctly.
    [[nodiscard]] virtual bool CheckWord(std::wstring_view word) const = 0;

    /// Check a word and optionally generate ranked correction suggestions.
    [[nodiscard]] virtual SpellCheckResult InspectWord(std::wstring_view word, size_t maxSuggestions = 5) const = 0;
};

/// Default no-op implementation used when no dictionary plugin is loaded.
class NullSpellCheckEngine final : public ISpellCheckEngine {
public:
    [[nodiscard]] std::wstring_view Name() const noexcept override { return L"NullSpellCheckEngine"; }
    [[nodiscard]] bool Initialize(const std::wstring&) override { return true; }
    [[nodiscard]] bool IsReady() const noexcept override { return false; }
    [[nodiscard]] bool CheckWord(std::wstring_view) const override { return true; }
    [[nodiscard]] SpellCheckResult InspectWord(std::wstring_view, size_t) const override { return {}; }
};

} // namespace ftg::plugins
