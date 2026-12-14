// Codegen probe: sixteen string constants plus a wildcard (C++20).
//
// eq<"..."> cases on a string subject go through the same inlined
// chain as integer literals, and each compares the length, then the
// characters over that fixed length. Before, GCC kept calls to
// operator== on string views out of line. The if chain
// below is the hand-written equivalent, for comparison by eye. See
// scripts/check_codegen.py.

#include <ptn/patternia.hpp>

#include <cstddef>
#include <string_view>

extern "C" int ptn_codegen_probe(const char *data,
                                 std::size_t size) {
  using namespace ptn::unqualified;
  return ptn::match(std::string_view(data, size))
         | on(ptn::eq<"get"> >> 1,
              ptn::eq<"set"> >> 2,
              ptn::eq<"del"> >> 3,
              ptn::eq<"incr"> >> 4,
              ptn::eq<"decr"> >> 5,
              ptn::eq<"keys"> >> 6,
              ptn::eq<"ping"> >> 7,
              ptn::eq<"echo"> >> 8,
              ptn::eq<"quit"> >> 9,
              ptn::eq<"hget"> >> 10,
              ptn::eq<"hset"> >> 11,
              ptn::eq<"lpush"> >> 12,
              ptn::eq<"rpush"> >> 13,
              ptn::eq<"expire"> >> 14,
              ptn::eq<"persist"> >> 15,
              ptn::eq<"append"> >> 16,
              _ >> 0);
}

extern "C" int ptn_codegen_reference(const char *data,
                                     std::size_t size) {
  const std::string_view s(data, size);
  if (s == "get")
    return 1;
  if (s == "set")
    return 2;
  if (s == "del")
    return 3;
  if (s == "incr")
    return 4;
  if (s == "decr")
    return 5;
  if (s == "keys")
    return 6;
  if (s == "ping")
    return 7;
  if (s == "echo")
    return 8;
  if (s == "quit")
    return 9;
  if (s == "hget")
    return 10;
  if (s == "hset")
    return 11;
  if (s == "lpush")
    return 12;
  if (s == "rpush")
    return 13;
  if (s == "expire")
    return 14;
  if (s == "persist")
    return 15;
  if (s == "append")
    return 16;
  return 0;
}
