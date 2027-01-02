#pragma once
#include <cstdint>
#include <string_view>

namespace evening {

struct OptionSpec {
    char short_name;
    std::string_view long_name;
    std::string_view description;
    std::uint32_t flag;
};

struct Options {
    const OptionSpec* data = nullptr;
    std::size_t size = 0;
    constexpr Options() = default;
    template<std::size_t N>
    constexpr Options(const OptionSpec (&items)[N]) : data(items), size(N) {}
    bool valid() const;
};

struct Operands {
    std::string_view usage;
    std::uint8_t minimum, maximum;
    bool text_tail;
    bool legacy;

    // Preserve old {name, description, accepts_args} declarations.
    constexpr Operands(bool accepts = false)
        : usage(accepts ? "[TEXT]" : ""), minimum(0), maximum(accepts ? 1 : 0),
          text_tail(accepts), legacy(true) {}
    constexpr Operands(std::string_view syntax, std::uint8_t min, std::uint8_t max,
                       bool text = false)
        : usage(syntax), minimum(min), maximum(max), text_tail(text), legacy(false) {}
};

struct CommandSpec {
    std::string_view name;
    std::string_view description;
    Operands operands{};
    Options options{};
    std::string_view details{};
    bool interactive_only = false;
};

// Optional, synchronous lookup. Values are copied as data, never tokenised again.
struct Variables {
    const void* context = nullptr;
    bool (*lookup)(const void*, std::string_view name, std::string_view& value) = nullptr;
    static bool valid_name(std::string_view);
};

// Operand views are valid only for the duration of the command callback.
class Arguments {
public:
    static constexpr std::size_t limit = 95;
    bool has(std::uint32_t flag) const { return (flags & flag) != 0; }
    std::size_t count() const { return used; }
    std::string_view operator[](std::size_t index) const;
    enum class Result { ok, help, option, quote, arity, variable, overflow };
    // Decode operands without interpreting leading switches.
    Result decode(Operands, std::string_view, Variables = {});
private:
    friend class Dispatcher;
    Result parse(const CommandSpec&, std::string_view, Variables);
    Result unpack(Operands, std::string_view, Variables, bool allow_empty);
    // Decoded operands share one dispatch-local buffer. NUL separators cost
    // at most the whitespace they replace plus a single trailing terminator.
    char bytes[limit + 1];
    std::uint32_t flags = 0;
    std::uint8_t used = 0;
};
}
