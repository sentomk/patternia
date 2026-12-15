// EXPECT_ERROR: [Patternia.on]: non-exhaustive match
// EXPECT_ERROR: value<Coin::Dime>
#include <ptn/patternia.hpp>

#include <cstdint>

enum class Coin : std::uint8_t {
  Penny,
  Nickel,
  Dime
};

int main() {
  using namespace ptn::unqualified;
  Coin c = Coin::Penny;
  return ptn::match(c)
         | on(ptn::eq<Coin::Penny> >> 1, ptn::eq<Coin::Nickel> >> 5);
}
