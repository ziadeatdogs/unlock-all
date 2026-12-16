#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace uwu::json {
// Minimal DOM used only for the two inventory documents. Replaces C++/WinRT so the
// toolchain does not need the Windows Runtime SDK or windowsapp.lib.
struct value {
    enum class kind_type { null_value, boolean, number, string, array, object };

    kind_type kind{kind_type::null_value};
    bool boolean{};
    double number{};
    std::string string;
    std::vector<value> array;
    std::vector<std::pair<std::string, value>> object;

    [[nodiscard]] const value* find(std::string_view key) const noexcept;
    [[nodiscard]] const value& required(std::string_view key) const;
};

// Throws std::runtime_error on malformed input, depth overflow, or invalid UTF-16 escapes.
[[nodiscard]] value parse(std::string_view text);

// Returns a quoted, escaped JSON string literal.
[[nodiscard]] std::string quote(std::string_view text);
}
