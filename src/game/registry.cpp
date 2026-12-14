// Registers every function of APROG.BIN with the machine, so a call through a code address reaches its port (or its
// stub), and the two port.h helpers that are not inline (after Stratos's src/game/registry.cpp). Arguments arrive as
// SH-2 registers r4..r7 and are converted to the port's parameter types.
#include <cstdio>
#include <utility>

#include "game/functions.h"

namespace spe::game {

namespace {

template <class T>
T from_reg(std::uint32_t v) {
    if constexpr (IsPtr<T>::value) return T(v);
    else return static_cast<T>(v);
}

template <class R>
std::uint32_t to_reg(R v) {
    if constexpr (IsPtr<R>::value) return v.addr;
    // Results the SH-2 code leaves in r1-r3 are not r0: a call through a code address gets 0.
    else if constexpr (std::is_class_v<R>) return 0;
    else return static_cast<std::uint32_t>(v);
}

template <class R, class... A, std::size_t... I>
std::uint32_t invoke(R (*f)(A...), const std::uint32_t* r, std::index_sequence<I...>) {
    // Parameters past r7 come from the SH-2 stack; a call through a code address passes 0 for them.
    if constexpr (std::is_void_v<R>) {
        f(from_reg<A>(r[I])...);
        return 0;
    } else {
        return to_reg(f(from_reg<A>(r[I])...));
    }
}

template <class R, class... A>
constexpr std::size_t arity(R (*)(A...)) { return sizeof...(A); }

template <auto F>
std::uint32_t thunk(std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7) {
    const std::uint32_t r[8] = {r4, r5, r6, r7, 0, 0, 0, 0};
    return invoke(F, r, std::make_index_sequence<arity(F)>{});
}

}  // namespace

void register_ported(sat::Machine& m) {
#define SPE_CODE(address, fn) m.register_code(address, &thunk<&fn>, #fn);
#include "registry.inc"  // generated into the build tree (src/game/CMakeLists.txt)
#undef SPE_CODE
}

std::uint32_t call(std::uint32_t address, std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7) {
    return sat::machine().call(address, r4, r5, r6, r7);
}

void unported(std::uint32_t address) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "reached unported function f_%08x (field %llu)", address,
                  static_cast<unsigned long long>(sat::machine().field));
    sat::fatal(buf);
}

}  // namespace spe::game
