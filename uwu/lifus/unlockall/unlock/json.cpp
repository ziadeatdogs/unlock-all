#include "lifus/unlockall/unlock/Json.h"
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <stdexcept>

namespace uwu::json {
namespace {
constexpr std::size_t depth_limit = 64;

struct parser {
    std::string_view text;
    std::size_t at{};

    [[noreturn]] void fail(const char* reason) const {
        throw std::runtime_error(std::string("json ") + reason);
    }

    [[nodiscard]] bool done() const noexcept {
        return at >= text.size();
    }

    [[nodiscard]] char peek() const {
        if (done())
            fail("unexpected end");
        return text[at];
    }

    void skip_space() noexcept {
        while (!done()) {
            const auto c = text[at];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
                break;
            ++at;
        }
    }

    void expect(char wanted) {
        if (done() || text[at] != wanted)
            fail("unexpected character");
        ++at;
    }

    [[nodiscard]] bool literal(std::string_view word) noexcept {
        if (text.size() - at < word.size() || text.substr(at, word.size()) != word)
            return false;
        at += word.size();
        return true;
    }

    static unsigned hex(char c) noexcept {
        if (c >= '0' && c <= '9')
            return static_cast<unsigned>(c - '0');
        if (c >= 'a' && c <= 'f')
            return static_cast<unsigned>(c - 'a' + 10);
        if (c >= 'A' && c <= 'F')
            return static_cast<unsigned>(c - 'A' + 10);
        return 16u;
    }

    [[nodiscard]] std::uint32_t hex4() {
        if (text.size() - at < 4)
            fail("truncated unicode escape");
        std::uint32_t result = 0;
        for (int i = 0; i < 4; ++i) {
            const auto digit = hex(text[at++]);
            if (digit >= 16)
                fail("invalid unicode escape");
            result = (result << 4) | digit;
        }
        return result;
    }

    static void utf8(std::string& out, std::uint32_t point) {
        if (point < 0x80) {
            out.push_back(static_cast<char>(point));
        } else if (point < 0x800) {
            out.push_back(static_cast<char>(0xc0 | (point >> 6)));
            out.push_back(static_cast<char>(0x80 | (point & 0x3f)));
        } else if (point < 0x10000) {
            out.push_back(static_cast<char>(0xe0 | (point >> 12)));
            out.push_back(static_cast<char>(0x80 | ((point >> 6) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | (point & 0x3f)));
        } else {
            out.push_back(static_cast<char>(0xf0 | (point >> 18)));
            out.push_back(static_cast<char>(0x80 | ((point >> 12) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | ((point >> 6) & 0x3f)));
            out.push_back(static_cast<char>(0x80 | (point & 0x3f)));
        }
    }

    [[nodiscard]] std::string parse_string() {
        expect('"');
        std::string out;
        for (;;) {
            if (done())
                fail("unterminated string");
            const auto c = static_cast<unsigned char>(text[at++]);
            if (c == '"')
                return out;
            if (c < 0x20)
                fail("control character in string");
            if (c != '\\') {
                out.push_back(static_cast<char>(c));
                continue;
            }
            if (done())
                fail("unterminated escape");
            const auto escaped = text[at++];
            switch (escaped) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                auto point = hex4();
                if (point >= 0xdc00 && point <= 0xdfff)
                    fail("unexpected low surrogate");
                if (point >= 0xd800 && point <= 0xdbff) {
                    if (text.size() - at < 2 || text[at] != '\\' || text[at + 1] != 'u')
                        fail("missing low surrogate");
                    at += 2;
                    const auto low = hex4();
                    if (low < 0xdc00 || low > 0xdfff)
                        fail("invalid low surrogate");
                    point = 0x10000 + ((point - 0xd800) << 10) + (low - 0xdc00);
                }
                utf8(out, point);
                break;
            }
            default:
                fail("invalid escape");
            }
        }
    }

    [[nodiscard]] value parse_number() {
        const auto begin = at;
        if (!done() && text[at] == '-')
            ++at;
        if (done())
            fail("truncated number");
        if (text[at] == '0') {
            ++at;
        } else if (text[at] >= '1' && text[at] <= '9') {
            while (!done() && text[at] >= '0' && text[at] <= '9')
                ++at;
        } else {
            fail("invalid number");
        }
        if (!done() && text[at] == '.') {
            ++at;
            if (done() || text[at] < '0' || text[at] > '9')
                fail("invalid fraction");
            while (!done() && text[at] >= '0' && text[at] <= '9')
                ++at;
        }
        if (!done() && (text[at] == 'e' || text[at] == 'E')) {
            ++at;
            if (!done() && (text[at] == '+' || text[at] == '-'))
                ++at;
            if (done() || text[at] < '0' || text[at] > '9')
                fail("invalid exponent");
            while (!done() && text[at] >= '0' && text[at] <= '9')
                ++at;
        }
        value result;
        result.kind = value::kind_type::number;
        const auto token = text.substr(begin, at - begin);
        const auto parsed = std::from_chars(token.data(), token.data() + token.size(), result.number);
        if (parsed.ec != std::errc{} || parsed.ptr != token.data() + token.size())
            fail("number out of range");
        return result;
    }

    [[nodiscard]] value parse_value(unsigned depth) {
        if (depth > depth_limit)
            fail("nesting too deep");
        skip_space();
        const auto c = peek();
        if (c == '{') {
            ++at;
            value result;
            result.kind = value::kind_type::object;
            skip_space();
            if (!done() && text[at] == '}') {
                ++at;
                return result;
            }
            for (;;) {
                skip_space();
                auto key = parse_string();
                skip_space();
                expect(':');
                auto member = parse_value(depth + 1);
                result.object.emplace_back(std::move(key), std::move(member));
                skip_space();
                const auto next = peek();
                if (next == ',') {
                    ++at;
                    continue;
                }
                if (next == '}') {
                    ++at;
                    return result;
                }
                fail("expected object separator");
            }
        }
        if (c == '[') {
            ++at;
            value result;
            result.kind = value::kind_type::array;
            skip_space();
            if (!done() && text[at] == ']') {
                ++at;
                return result;
            }
            for (;;) {
                result.array.push_back(parse_value(depth + 1));
                skip_space();
                const auto next = peek();
                if (next == ',') {
                    ++at;
                    continue;
                }
                if (next == ']') {
                    ++at;
                    return result;
                }
                fail("expected array separator");
            }
        }
        if (c == '"') {
            value result;
            result.kind = value::kind_type::string;
            result.string = parse_string();
            return result;
        }
        if (c == '-' || (c >= '0' && c <= '9'))
            return parse_number();
        if (literal("true")) {
            value result;
            result.kind = value::kind_type::boolean;
            result.boolean = true;
            return result;
        }
        if (literal("false")) {
            value result;
            result.kind = value::kind_type::boolean;
            return result;
        }
        if (literal("null"))
            return value{};
        fail("invalid value");
    }
};
}

const value* value::find(std::string_view key) const noexcept {
    if (kind != kind_type::object)
        return nullptr;
    for (const auto& [name, member] : object)
        if (name == key)
            return &member;
    return nullptr;
}

const value& value::required(std::string_view key) const {
    const auto member = find(key);
    if (!member)
        throw std::runtime_error("json required member is missing");
    return *member;
}

value parse(std::string_view text) {
    parser state{text};
    auto result = state.parse_value(0);
    state.skip_space();
    if (!state.done())
        state.fail("trailing content");
    return result;
}

std::string quote(std::string_view text) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.reserve(text.size() + 2);
    out.push_back('"');
    for (const char raw : text) {
        const auto c = static_cast<unsigned char>(raw);
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out.push_back(digits[c >> 4]);
                out.push_back(digits[c & 0x0f]);
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }
    out.push_back('"');
    return out;
}
}
