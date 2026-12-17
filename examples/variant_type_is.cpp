#include <iostream>
#include <string>
#include <variant>

#include "ptn/patternia.hpp"

using namespace ptn;

struct Point {
  int x;
  int y;
};

std::string
describe(const std::variant<int, std::string, Point> &v) {
  return match(v)
         | on(
             is<int>() >> "int",
             $(is<std::string>()) >>
                 [](const std::string &s) { return "str:" + s; },
             is<Point>($(has<&Point::x, &Point::y>)) >>
                 [](int x, int y) {
                   return "pt:" + std::to_string(x + y);
                 },
             _ >> [] { return std::string("other"); });
}

std::string
describe_as(const std::variant<int, std::string, Point> &v) {
  constexpr auto point = has<&Point::x, &Point::y>;
  return match(v)
         | on(
             is<int>() >> "int",
             $(is<std::string>())[_ != ""] >>
                 [](const std::string &s) { return "str:" + s; },
             is<Point>(point($[_ > 0], $[_ > 0])) >>
                 [](int x, int y) {
                   return "pt:" + std::to_string(x + y);
                 },
             _ >> [] { return std::string("other"); });
}

int main() {
  std::variant<int, std::string, Point> v = 7;
  std::cout << describe(v) << "\n";

  v = std::string("");
  std::cout << describe_as(v) << "\n";

  v = Point{2, 3};
  std::cout << describe(v) << "\n";
}
