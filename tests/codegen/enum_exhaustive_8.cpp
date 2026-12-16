// Codegen probe: a complete match on an eight-enumerator enum, with
// no `_`.
//
// A value that is no enumerator throws ptn::bad_domain, so the list
// needs no fallback, but it must still use keyed dispatch, and its
// miss must not take the subject's address (#208).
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

extern "C" int ptn_codegen_probe(Op op) {
  using namespace ptn;
  return match(op)
         | on(eq<Op::A> >> 3,
              eq<Op::B> >> 9,
              eq<Op::C> >> 4,
              eq<Op::D> >> 1,
              eq<Op::E> >> 7,
              eq<Op::F> >> 2,
              eq<Op::G> >> 8,
              eq<Op::H> >> 6);
}
