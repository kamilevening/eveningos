#include <eveningos/commands/arguments.hpp>
#include <cstring>

namespace evening {
namespace {
bool letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}
bool initial(char c) { return letter(c) || c == '_'; }
bool identifier(char c) { return initial(c) || (c >= '0' && c <= '9'); }
bool space(char c) { return c == ' ' || c == '\t'; }
}

bool Variables::valid_name(std::string_view name) {
    if (name.empty() || !initial(name.front())) return false;
    for (char c : name) if (!identifier(c)) return false;
    return true;
}

bool Options::valid() const {
    if (size > 32 || (size && !data)) return false;
    std::uint32_t mask = 0;
    for (std::size_t i = 0; i < size; ++i) {
        const auto& item = data[i];
        const auto bit = item.flag;
        if (!bit || (bit & (bit - 1)) || (mask & bit)) return false;
        mask |= bit;
        if (!letter(item.short_name) || item.short_name == 'h' || item.description.empty() ||
            item.long_name.empty() || item.long_name == "help" || !letter(item.long_name.front()))
            return false;
        for (char c : item.long_name)
            if (!letter(c) && c != '-' && !(c >= '0' && c <= '9')) return false;
        for (std::size_t j = 0; j < i; ++j)
            if (data[j].short_name == item.short_name || data[j].long_name == item.long_name)
                return false;
    }
    return true;
}

std::string_view Arguments::operator[](std::size_t index) const {
    if (index >= used) return {};
    const char* p = bytes;
    for (std::size_t i = 0; i < index; ++i) p += std::strlen(p) + 1;
    return p;
}

Arguments::Result Arguments::parse(const CommandSpec& spec, std::string_view input, Variables vars) {
    const auto& params = spec.operands;
    bool help = false;
    // Options precede the first positional operand. Quoted tokens are data.
    while (input.size() > 1 && input.front() == '-' && !space(input[1])) {
        auto token = input.substr(0, input.find_first_of(" \t"));
        input.remove_prefix(token.size());
        while (!input.empty() && space(input.front())) input.remove_prefix(1);
        if (token == "--") {
            if (!params.maximum) return Result::arity;
            break;
        }
        const bool full = token[1] == '-';
        token.remove_prefix(full ? 2 : 1);
        while (!token.empty()) {
            if (full ? token == "help" : token.front() == 'h') {
                help = true;
            } else {
                std::size_t i = 0;
                for (; i < spec.options.size; ++i) {
                    const auto& opt = spec.options.data[i];
                    if (full ? token == opt.long_name : token.front() == opt.short_name) {
                        flags |= opt.flag;
                        break;
                    }
                }
                if (i == spec.options.size) return Result::option;
            }
            token.remove_prefix(full ? token.size() : 1);
        }
    }
    if (help) return Result::help;
    return unpack(params, input, vars, false);
}

Arguments::Result Arguments::decode(Operands params, std::string_view input, Variables vars) {
    used = 0;
    flags = 0;
    while (!input.empty() && space(input.front())) input.remove_prefix(1);
    return unpack(params, input, vars, true);
}

Arguments::Result Arguments::unpack(Operands params, std::string_view input, Variables vars, bool allow_empty) {
    if (input.size() > limit || input.find('\0') != input.npos) return Result::overflow;
    char* dst = bytes;
    const auto end = bytes + sizeof bytes;
    while (!input.empty()) {
        if (used == params.maximum) return Result::arity;
        const bool text = params.text_tail && used + 1 == params.maximum;
        const auto start = dst;
        char quote = 0;
        while (!input.empty()) {
            char c = input.front();
            input.remove_prefix(1);
            if (!quote && !text && space(c)) break;
            if (c == quote && quote) { quote = 0; continue; }
            if (!quote && (c == '"' || c == '\'')) { quote = c; continue; }
            if (vars.lookup && c == '$' && quote != '\'' && !input.empty() && initial(input.front())) {
                std::size_t n = 1;
                while (n < input.size() && identifier(input[n])) ++n;
                std::string_view value;
                if (!vars.lookup(vars.context, input.substr(0, n), value)) return Result::variable;
                if (value.size() >= static_cast<std::size_t>(end - dst) ||
                    value.find('\0') != value.npos) return Result::overflow;
                if (!value.empty()) std::memcpy(dst, value.data(), value.size());
                dst += value.size();
                input.remove_prefix(n);
                continue;
            }
            if (c == '\\' && quote != '\'' && !input.empty()) {
                const char next = input.front();
                if (next == '"' || next == '\'' || next == '\\' || space(next) ||
                    (vars.lookup && next == '$')) {
                    c = next;
                    input.remove_prefix(1);
                }
            }
            if (end - dst < 2) return Result::overflow;
            *dst++ = c;
        }
        if (quote) return Result::quote;
        if (dst == start && !text && !allow_empty) return Result::arity;
        if (dst == end) return Result::overflow;
        *dst++ = 0;
        ++used;
        while (!input.empty() && space(input.front())) input.remove_prefix(1);
    }
    return used < params.minimum ? Result::arity : Result::ok;
}
}
