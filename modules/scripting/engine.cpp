#include <eveningos/scripting/engine.hpp>
#include <cstdlib>
extern "C" {
#include <lua.h>
}

namespace evening::scripting {
namespace {
struct State {
    Console& out;
    std::size_t used = 0;
    std::size_t remaining = 4096;
    bool limited = false;
};

void* allocate(void* context, void* ptr, std::size_t old, std::size_t size) {
    auto& state = *static_cast<State*>(context);
    if (!ptr) old = 0; // Lua supplies a type tag for new objects.
    if (!size) {
        std::free(ptr);
        state.used -= old;
        return nullptr;
    }
    if (size > max_heap - (state.used - old)) return nullptr;
    auto* block = std::realloc(ptr, size);
    if (block) state.used = state.used - old + size;
    return block;
}

State& state_of(lua_State* vm) {
    void* context;
    lua_getallocf(vm, &context);
    return *static_cast<State*>(context);
}

void stop(lua_State* vm, lua_Debug*) {
    state_of(vm).limited = true;
    lua_pushnil(vm);
    lua_error(vm);
}

void emit(lua_State* vm, vfs::View bytes) {
    auto& state = state_of(vm);
    if (bytes.size() > state.remaining) stop(vm, nullptr);
    state.remaining -= bytes.size();
    state.out.write(bytes);
}

int print(lua_State* vm) {
    for (int i = 1; i <= lua_gettop(vm); ++i) {
        if (i > 1) emit(vm, "\t");
        std::size_t size;
        if (auto* text = lua_tolstring(vm, i, &size)) emit(vm, {text, size});
        else if (lua_isboolean(vm, i)) emit(vm, lua_toboolean(vm, i) ? "true" : "false");
        else emit(vm, lua_typename(vm, lua_type(vm, i)));
    }
    emit(vm, "\n");
    return 0;
}

// Only expose explicit bindings. No host files, native modules or binary chunks.
// Keep non-trivial C++ objects outside Lua's protected error boundary.
int init(lua_State* vm) {
    lua_pushcfunction(vm, print);
    lua_setglobal(vm, "print");
    return 0;
}

struct Source {
    vfs::File& file;
    char bytes[128];
    bool failed = false;
};

const char* read(lua_State*, void* data, std::size_t* size) {
    auto& source = *static_cast<Source*>(data);
    *size = 0;
    if (source.failed || source.file.tell() == source.file.size()) return nullptr;
    const auto part = source.file.read(source.bytes, sizeof source.bytes);
    if (part.error != vfs::Error::ok || !part.count) {
        source.failed = true;
        return nullptr;
    }
    *size = part.count;
    return source.bytes;
}
}

Result execute(vfs::Vfs& fs, vfs::View path, Console& out) {
    if (path.size() < 4 || path.substr(path.size()-4) != ".eos") return Result::extension;
    auto file = fs.open(path);
    if (!file) return file.open_error() == vfs::Error::missing ? Result::missing : Result::io;
    if (file.size() > max_source) return Result::too_large;
    State state{out};
    lua_State* vm = lua_newstate(allocate, &state);
    if (!vm) return Result::memory;
    Source source{file, {}};
    lua_pushcfunction(vm, init);
    int rc = lua_pcall(vm, 0, 0, 0);
    if (rc == LUA_OK) rc = lua_load(vm, read, &source, "=script", "t");
    const bool io_error = file.close() != vfs::Error::ok || source.failed;
    if (!io_error && rc == LUA_OK) {
        lua_sethook(vm, stop, LUA_MASKCOUNT, max_instructions);
        rc = lua_pcall(vm, 0, 0, 0);
    }
    lua_close(vm);
    if (io_error) return Result::io;
    if (state.limited) return Result::limit;
    if (rc == LUA_ERRMEM) return Result::memory;
    if (rc == LUA_ERRSYNTAX) return Result::syntax;
    return rc == LUA_OK ? Result::ok : Result::runtime;
}

void report(Result result, vfs::View path, Console& out) {
    if (result == Result::ok) return;
    constexpr const char* errors[] = {"", "not found", "cannot read", "expected .eos",
        "script too large", "syntax error", "runtime error", "out of memory", "execution limit"};
    out.write(path);
    out.write(": ");
    out.write(errors[static_cast<unsigned>(result)]);
    out.write("\n");
}
}
