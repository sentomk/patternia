// Codegen probe: on<E> over an eight-enumerator enum, from a byte.
//
// on<E> checks the byte, then matches an owned E. The owned match
// has no `_`, and must still use keyed dispatch (#208).
// See scripts/check_codegen.py.

#include <ptn/patternia.hpp>

#include <cstdint>

enum class Op : std::uint8_t {
  A,
  B,
  C,
  D,
  E,
  F,
  G,
  H
};

extern "C" int ptn_codegen_probe(std::uint8_t op) {
  using namespace ptn;
  return match(op)
         | on<Op>(eq<Op::A> >> 3,
                  eq<Op::B> >> 9,
                  eq<Op::C> >> 4,
                  eq<Op::D> >> 1,
                  eq<Op::E> >> 7,
                  eq<Op::F> >> 2,
                  eq<Op::G> >> 8,
                  eq<Op::H> >> 6);
}
