// Alias has Nickel's value: its case can never be selected.
// EXPECT_ERROR: redundant_case<3>
#include <ptn/patternia.hpp>

#include <cstdint>

enum class Coin : std::uint8_t {
  Penny,
  Nickel,
  Alias = Nickel
};

int main() {
  using namespace ptn::unqualified;
  Coin c = Coin::Penny;
  return ptn::match(c)
         | on(ptn::eq<Coin::Penny> >> 1,
              ptn::eq<Coin::Nickel> >> 5,
              ptn::eq<Coin::Alias> >> 6);
}
