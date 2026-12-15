// EXPECT_ERROR: [Patternia.on]: on<E> takes a subject of type E
#include <ptn/patternia.hpp>

#include <cstdint>
#include <string>

enum class Status : std::uint8_t {
  Ok,
  Failed
};

int main() {
  using namespace ptn::unqualified;
  return ptn::match(std::string("ok"))
         | on<Status>(ptn::eq<Status::Ok> >> 1, _ >> 2);
}
