#pragma once

// Parity kernels: each scenario is one API shape written twice, with
// Patternia (ptn_<name>) and by hand (hand_<name>), over the same
// workload. The kernels loop over the workload themselves, so that
// the code a compiler emits inside a hot loop is what is measured,
// and the handlers capture state and have side effects, as real
// handlers do.
//
// bench_parity.cpp times each pair; scripts/bench_parity.py also
// compiles this header alone to compare the code of each pair.

#include <ptn/patternia.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#if defined(_MSC_VER) && !defined(__clang__)
#define PTN_PARITY_KERNEL extern "C" __declspec(noinline)
#define PTN_PARITY_NOINLINE_LAMBDA
#else
#define PTN_PARITY_KERNEL          extern "C" __attribute__((noinline))
// After a lambda's parameter list: keeps the lambda out of line.
#define PTN_PARITY_NOINLINE_LAMBDA __attribute__((noinline))
#endif

namespace parity {

  using namespace ptn::unqualified;
  using i64 = std::int64_t;

  // --- Workloads
  // ----------------------------------------------------

  enum class Op : std::uint8_t {
    Inc,
    Dec,
    Left,
    Right,
    Zero,
    Mul,
    Jz,
    Jnz
  };

  struct Ins {
    std::uint8_t op;
    int          arg;
  };

  struct Point {
    int x;
    int y;
  };

  // IR nodes for the variant scenarios.
  struct Add {
    int n;
  };
  struct Sub {
    int n;
  };
  struct Move {
    int n;
  };
  struct Zero {};
  struct Out {};
  struct In {};
  struct Loop {
    int target;
  };
  struct End {
    int target;
  };
  struct MulN {
    int off;
    int f;
  };
  struct Scan {
    int step;
  };
  using Node = std::
      variant<Add, Sub, Move, Zero, Out, In, Loop, End, MulN, Scan>;
  using Small    = std::variant<int, double, std::string>;
  using Abc      = std::variant<Add, Sub, Move>;
  using OpOrName = std::variant<Op, std::string>;

  struct Workload {
    std::vector<int>                 ints;    // in [0, 16)
    std::vector<int>                 wide;    // in [0, 100)
    std::vector<std::uint8_t>        bytes;   // in [0, 8)
    std::vector<Ins>                 program; // ops in [0, 8)
    std::vector<Small>               smalls;
    std::vector<Node>                nodes;
    std::vector<std::optional<int>>  maybes;
    std::vector<Point>               points;
    std::vector<std::pair<int, int>> pairs; // each in [0, 4)
    std::vector<std::pair<Abc, Abc>> abc_pairs;
    std::vector<OpOrName>            op_or_names;
    std::vector<std::string_view>    words;
  };

  inline Workload make_workload(std::size_t n) {
    Workload      w;
    std::uint32_t s    = 12345u;
    auto          next = [&] {
      s = s * 1664525u + 1013904223u;
      return s >> 8;
    };
    static const std::string_view vocabulary[] = {
        "add", "sub", "mul", "div", "load", "store", "jump"};
    for (std::size_t i = 0; i < n; ++i) {
      const auto r = next();
      w.ints.push_back(static_cast<int>(r % 16));
      w.wide.push_back(static_cast<int>(r % 100));
      w.bytes.push_back(static_cast<std::uint8_t>(r % 8));
      w.program.push_back(Ins{static_cast<std::uint8_t>(r % 8),
                              static_cast<int>((r >> 4) % 5) + 1});
      switch (r % 3) {
      case 0:
        w.smalls.emplace_back(static_cast<int>(r % 100));
        break;
      case 1:
        w.smalls.emplace_back(static_cast<double>(r % 50) / 2);
        break;
      default:
        w.smalls.emplace_back(std::string(r % 7, 'x'));
        break;
      }
      const int k = static_cast<int>((r >> 3) % 5) - 2;
      switch (r % 10) {
      case 0:
        w.nodes.emplace_back(Add{k});
        break;
      case 1:
        w.nodes.emplace_back(Sub{k});
        break;
      case 2:
        w.nodes.emplace_back(Move{k});
        break;
      case 3:
        w.nodes.emplace_back(Zero{});
        break;
      case 4:
        w.nodes.emplace_back(Out{});
        break;
      case 5:
        w.nodes.emplace_back(In{});
        break;
      case 6:
        w.nodes.emplace_back(Loop{k});
        break;
      case 7:
        w.nodes.emplace_back(End{k});
        break;
      case 8:
        w.nodes.emplace_back(MulN{k, 3});
        break;
      default:
        w.nodes.emplace_back(Scan{k});
        break;
      }
      if (r % 4 == 0)
        w.maybes.emplace_back(std::nullopt);
      else
        w.maybes.emplace_back(static_cast<int>(r % 10));
      w.points.push_back(Point{static_cast<int>(r % 3),
                               static_cast<int>((r >> 2) % 3)});
      w.pairs.emplace_back(static_cast<int>(r % 4),
                           static_cast<int>((r >> 2) % 4));
      auto abc = [](std::uint32_t v, int k2) -> Abc {
        switch (v % 3) {
        case 0:
          return Add{k2};
        case 1:
          return Sub{k2};
        default:
          return Move{k2};
        }
      };
      w.abc_pairs.emplace_back(abc(r, k), abc(r >> 2, k + 1));
      if (r % 9 == 0)
        w.op_or_names.emplace_back(std::string("name"));
      else
        w.op_or_names.emplace_back(static_cast<Op>(r % 8));
      w.words.push_back(vocabulary[r % 7]);
    }
    return w;
  }

  // The interpreter state the VM scenarios update.
  struct Vm {
    std::vector<int> tape = std::vector<int>(64);
    std::size_t      dp   = 0;
    i64              acc  = 0;
  };

  constexpr std::size_t k_mask = 63;

} // namespace parity

// --- 1. Dense literals, constant results
// ------------------------------

PTN_PARITY_KERNEL parity::i64
                  ptn_literal_values(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (int x : w.ints) {
    sum += ptn::match(x)
           | on(ptn::eq<0> >> 3,
                ptn::eq<1> >> 9,
                ptn::eq<2> >> 4,
                ptn::eq<3> >> 1,
                ptn::eq<4> >> 7,
                ptn::eq<5> >> 2,
                ptn::eq<6> >> 8,
                ptn::eq<7> >> 6,
                _ >> 0);
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_literal_values(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (int x : w.ints) {
    switch (x) {
    case 0:
      sum += 3;
      break;
    case 1:
      sum += 9;
      break;
    case 2:
      sum += 4;
      break;
    case 3:
      sum += 1;
      break;
    case 4:
      sum += 7;
      break;
    case 5:
      sum += 2;
      break;
    case 6:
      sum += 8;
      break;
    case 7:
      sum += 6;
      break;
    default:
      break;
    }
  }
  return sum;
}

// --- 2-6. A bytecode loop with capturing handlers
// --------------------

// The cases of the VM, over a subject whose literals are V(...).
#define PTN_PARITY_VM_CASES(V)                                      \
  ptn::eq<V(Inc)> >> [&] { vm.tape[vm.dp] += ins.arg; },            \
      ptn::eq<V(Dec)> >> [&] { vm.tape[vm.dp] -= ins.arg; },        \
      ptn::eq<V(Left)> >> [&] { vm.dp = (vm.dp - 1) & k_mask; },    \
      ptn::eq<V(Right)> >> [&] { vm.dp = (vm.dp + 1) & k_mask; },   \
      ptn::eq<V(Zero)> >> [&] { vm.tape[vm.dp] = 0; },              \
      ptn::eq<V(Mul)> >>                                            \
          [&] {                                                     \
            vm.tape[(vm.dp + 1) & k_mask] += vm.tape[vm.dp]         \
                                             * ins.arg;             \
          },                                                        \
      ptn::eq<V(Jz)> >>                                             \
          [&] {                                                     \
            if (vm.tape[vm.dp] == 0)                                \
              vm.acc += ins.arg;                                    \
          },                                                        \
      ptn::eq<V(Jnz)> >> [&] {                                      \
        if (vm.tape[vm.dp] != 0)                                    \
          vm.acc -= ins.arg;                                        \
      }

#define PTN_PARITY_ENUM(x) Op::x
#define PTN_PARITY_BYTE(x) static_cast<std::uint8_t>(Op::x)

#define PTN_PARITY_VM_SWITCH(op)                                    \
  switch (op) {                                                     \
  case Op::Inc:                                                     \
    vm.tape[vm.dp] += ins.arg;                                      \
    break;                                                          \
  case Op::Dec:                                                     \
    vm.tape[vm.dp] -= ins.arg;                                      \
    break;                                                          \
  case Op::Left:                                                    \
    vm.dp = (vm.dp - 1) & k_mask;                                   \
    break;                                                          \
  case Op::Right:                                                   \
    vm.dp = (vm.dp + 1) & k_mask;                                   \
    break;                                                          \
  case Op::Zero:                                                    \
    vm.tape[vm.dp] = 0;                                             \
    break;                                                          \
  case Op::Mul:                                                     \
    vm.tape[(vm.dp + 1) & k_mask] += vm.tape[vm.dp] * ins.arg;      \
    break;                                                          \
  case Op::Jz:                                                      \
    if (vm.tape[vm.dp] == 0)                                        \
      vm.acc += ins.arg;                                            \
    break;                                                          \
  case Op::Jnz:                                                     \
    if (vm.tape[vm.dp] != 0)                                        \
      vm.acc -= ins.arg;                                            \
    break;                                                          \
  }

// 2. Borrowed byte subject, with `_`.
PTN_PARITY_KERNEL parity::i64
                  ptn_vm_byte(const parity::Workload &w) {
  using namespace parity;
  Vm vm;
  for (const Ins &ins : w.program) {
    std::uint8_t op = ins.op;
    ptn::match(op)
        | on(PTN_PARITY_VM_CASES(PTN_PARITY_BYTE), _ >> [] {});
  }
  return vm.acc + vm.tape[vm.dp];
}

PTN_PARITY_KERNEL parity::i64
                  hand_vm_byte(const parity::Workload &w) {
  using namespace parity;
  Vm vm;
  for (const Ins &ins : w.program) {
    PTN_PARITY_VM_SWITCH(static_cast<Op>(ins.op))
  }
  return vm.acc + vm.tape[vm.dp];
}

// 3. Owned byte subject, with `_`.
PTN_PARITY_KERNEL parity::i64
                  ptn_vm_byte_owned(const parity::Workload &w) {
  using namespace parity;
  Vm vm;
  for (const Ins &ins : w.program) {
    ptn::match(std::uint8_t{ins.op})
        | on(PTN_PARITY_VM_CASES(PTN_PARITY_BYTE), _ >> [] {});
  }
  return vm.acc + vm.tape[vm.dp];
}

// 4. Exhaustive enumeration, borrowed, no `_`.
PTN_PARITY_KERNEL parity::i64
                  ptn_vm_enum_exhaustive(const parity::Workload &w) {
  using namespace parity;
  Vm vm;
  for (const Ins &ins : w.program) {
    Op op = static_cast<Op>(ins.op);
    ptn::match(op) | on(PTN_PARITY_VM_CASES(PTN_PARITY_ENUM));
  }
  return vm.acc + vm.tape[vm.dp];
}

// 5. on<E>: an integer checked against the enumerators.
PTN_PARITY_KERNEL parity::i64
                  ptn_vm_on_domain(const parity::Workload &w) {
  using namespace parity;
  Vm vm;
  for (const Ins &ins : w.program) {
    ptn::match(ins.op)
        | on<Op>(PTN_PARITY_VM_CASES(PTN_PARITY_ENUM));
  }
  return vm.acc + vm.tape[vm.dp];
}

PTN_PARITY_KERNEL parity::i64
                  hand_vm_on_domain(const parity::Workload &w) {
  using namespace parity;
  Vm vm;
  for (const Ins &ins : w.program) {
    if (ins.op > 7)
      throw std::out_of_range("op");
    PTN_PARITY_VM_SWITCH(static_cast<Op>(ins.op))
  }
  return vm.acc + vm.tape[vm.dp];
}

// 6. The case pack built once, before the loop.
PTN_PARITY_KERNEL parity::i64
                  ptn_vm_hoisted(const parity::Workload &w) {
  using namespace parity;
  Vm   vm;
  Ins  ins{};
  auto dispatch = on(PTN_PARITY_VM_CASES(PTN_PARITY_ENUM));
  for (const Ins &current : w.program) {
    ins   = current;
    Op op = static_cast<Op>(ins.op);
    ptn::match(op) | dispatch;
  }
  return vm.acc + vm.tape[vm.dp];
}

// 7. Two cold handlers that grow the tape: they stay out of line.
PTN_PARITY_KERNEL parity::i64
                  ptn_vm_cold(const parity::Workload &w) {
  using namespace parity;
  std::vector<int> tape(8);
  std::size_t      dp  = 0;
  i64              acc = 0;
  for (const Ins &ins : w.program) {
    Op op = static_cast<Op>(ins.op);
    ptn::match(op)
        | on(
            ptn::eq<Op::Inc> >> [&] { tape[dp] += ins.arg; },
            ptn::eq<Op::Dec> >> [&] { tape[dp] -= ins.arg; },
            ptn::eq<Op::Left> >> [&] { dp = dp == 0 ? 0 : dp - 1; },
            ptn::eq<Op::Right> >>
                [&] {
                  if (++dp == tape.size())
                    tape.resize(tape.size() * 2);
                },
            ptn::eq<Op::Zero> >> [&] { tape[dp] = 0; },
            ptn::eq<Op::Mul> >>
                [&] {
                  if (dp + 1 == tape.size())
                    tape.resize(tape.size() * 2);
                  tape[dp + 1] += tape[dp] * ins.arg;
                },
            ptn::eq<Op::Jz> >>
                [&] {
                  if (tape[dp] == 0)
                    acc += ins.arg;
                },
            ptn::eq<Op::Jnz> >>
                [&] {
                  if (tape[dp] != 0)
                    acc -= ins.arg;
                });
  }
  return acc + tape[dp] + static_cast<i64>(tape.size());
}

PTN_PARITY_KERNEL parity::i64
                  hand_vm_cold(const parity::Workload &w) {
  using namespace parity;
  std::vector<int> tape(8);
  std::size_t      dp  = 0;
  i64              acc = 0;
  for (const Ins &ins : w.program) {
    switch (static_cast<Op>(ins.op)) {
    case Op::Inc:
      tape[dp] += ins.arg;
      break;
    case Op::Dec:
      tape[dp] -= ins.arg;
      break;
    case Op::Left:
      dp = dp == 0 ? 0 : dp - 1;
      break;
    case Op::Right:
      if (++dp == tape.size())
        tape.resize(tape.size() * 2);
      break;
    case Op::Zero:
      tape[dp] = 0;
      break;
    case Op::Mul:
      if (dp + 1 == tape.size())
        tape.resize(tape.size() * 2);
      tape[dp + 1] += tape[dp] * ins.arg;
      break;
    case Op::Jz:
      if (tape[dp] == 0)
        acc += ins.arg;
      break;
    case Op::Jnz:
      if (tape[dp] != 0)
        acc -= ins.arg;
      break;
    }
  }
  return acc + tape[dp] + static_cast<i64>(tape.size());
}

// 8. One handler stays out of line. The call receives its handler's
// address; if that were the handler in the case pack, the pack would
// escape and every other handler's captures be stored on each call.
PTN_PARITY_KERNEL parity::i64
                  ptn_vm_outlined(const parity::Workload &w) {
  using namespace parity;
  i64 a = 0, b = 0, c = 0, n = 0;
  for (const Ins &ins : w.program) {
    Op op = static_cast<Op>(ins.op);
    ptn::match(op)
        | on(
            ptn::eq<Op::Inc> >> [&] { a += ins.arg; },
            ptn::eq<Op::Dec> >> [&] { b += ins.arg; },
            ptn::eq<Op::Left> >> [&] { c += ins.arg; },
            ptn::eq<Op::Right> >> [&] { a -= b; },
            ptn::eq<Op::Zero> >> [&] { b ^= c; },
            ptn::eq<Op::Mul> >> [&] { c *= 3; },
            ptn::eq<Op::Jz> >>
                [&]() PTN_PARITY_NOINLINE_LAMBDA { n += a; },
            _ >> [&] { ++n; });
  }
  return a + b + c + n;
}

PTN_PARITY_KERNEL parity::i64
                  hand_vm_outlined(const parity::Workload &w) {
  using namespace parity;
  i64  a = 0, b = 0, c = 0, n = 0;
  auto outlined = [&]() PTN_PARITY_NOINLINE_LAMBDA { n += a; };
  for (const Ins &ins : w.program) {
    switch (static_cast<Op>(ins.op)) {
    case Op::Inc:
      a += ins.arg;
      break;
    case Op::Dec:
      b += ins.arg;
      break;
    case Op::Left:
      c += ins.arg;
      break;
    case Op::Right:
      a -= b;
      break;
    case Op::Zero:
      b ^= c;
      break;
    case Op::Mul:
      c *= 3;
      break;
    case Op::Jz:
      outlined();
      break;
    default:
      ++n;
      break;
    }
  }
  return a + b + c + n;
}

// --- 9-11. Intervals and guards
// ---------------------------------------

#define PTN_PARITY_GRADE_HANDLERS                                   \
  [&] { sum += 1; }, [&] { sum += x; }, [&] { sum -= 2; },          \
      [&] { sum ^= x; }, [&] { sum += 5; }

PTN_PARITY_KERNEL parity::i64 ptn_within(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (int x : w.wide) {
    ptn::match(x)
        | on<ptn::within<0, 100>>(
            ptn::range<0, 10> >> [&] { sum += 1; },
            ptn::range<10, 30> >> [&] { sum += x; },
            ptn::range<30, 60> >> [&] { sum -= 2; },
            ptn::range<60, 90> >> [&] { sum ^= x; },
            ptn::range<90, 100> >> [&] { sum += 5; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64 ptn_ranges(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (int x : w.wide) {
    ptn::match(x)
        | on(
            ptn::range<0, 10> >> [&] { sum += 1; },
            ptn::range<10, 30> >> [&] { sum += x; },
            ptn::range<30, 60> >> [&] { sum -= 2; },
            ptn::range<60, 90> >> [&] { sum ^= x; },
            _ >> [&] { sum += 5; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64 ptn_guards(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (int x : w.wide) {
    ptn::match(x)
        | on(
            $[_ < 10] >> [&](int) { sum += 1; },
            $[_ < 30] >> [&](int v) { sum += v; },
            $[_ < 60] >> [&](int) { sum -= 2; },
            $[_ < 90] >> [&](int v) { sum ^= v; },
            _ >> [&] { sum += 5; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_intervals(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (int x : w.wide) {
    if (x < 10)
      sum += 1;
    else if (x < 30)
      sum += x;
    else if (x < 60)
      sum -= 2;
    else if (x < 90)
      sum ^= x;
    else
      sum += 5;
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_within(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (int x : w.wide) {
    if (x < 0 || x >= 100)
      throw std::out_of_range("x");
    if (x < 10)
      sum += 1;
    else if (x < 30)
      sum += x;
    else if (x < 60)
      sum -= 2;
    else if (x < 90)
      sum ^= x;
    else
      sum += 5;
  }
  return sum;
}

// --- 11-13. Variants
// ---------------------------------------------------

PTN_PARITY_KERNEL parity::i64
                  ptn_variant_small(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const Small &v : w.smalls) {
    ptn::match(v)
        | on(
            ptn::is<int>($) >> [&](int x) { sum += x; },
            ptn::is<double>($) >>
                [&](double d) { sum += static_cast<i64>(d); },
            ptn::is<std::string>($) >>
                [&](const std::string &s) {
                  sum += static_cast<i64>(s.size());
                });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_variant_small(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const Small &v : w.smalls) {
    switch (v.index()) {
    case 0:
      sum += *std::get_if<0>(&v);
      break;
    case 1:
      sum += static_cast<i64>(*std::get_if<1>(&v));
      break;
    case 2:
      sum += static_cast<i64>(std::get_if<2>(&v)->size());
      break;
    default:
      break;
    }
  }
  return sum;
}

// The shape of an IR pass: ten alternatives, bindings, a guard and a
// member subpattern.
PTN_PARITY_KERNEL parity::i64
                  ptn_variant_large(const parity::Workload &w) {
  using namespace parity;
  i64 sum   = 0;
  int depth = 0;
  for (const Node &n : w.nodes) {
    ptn::match(n)
        | on(
            ptn::is<Add>(ptn::has<&Add::n>($[_ > 0])) >>
                [&](int k) { sum += k; },
            ptn::is<Add>(ptn::has<&Add::n>($)) >>
                [&](int k) { sum -= k; },
            ptn::is<Sub>(ptn::has<&Sub::n>($)) >>
                [&](int k) { sum -= 2 * k; },
            ptn::is<Move>(ptn::has<&Move::n>(0)) >>
                [&] { sum += 100; },
            ptn::is<Move>(ptn::has<&Move::n>($)) >>
                [&](int k) { depth += k; },
            ptn::is<Zero> >> [&] { sum = 0; },
            ptn::is<Out> >> [&] { sum += depth; },
            ptn::is<In> >> [&] { --depth; },
            ptn::is<Loop>(ptn::has<&Loop::target>($)) >>
                [&](int t) { sum += t * 3; },
            ptn::is<End>(ptn::has<&End::target>($)) >>
                [&](int t) { sum -= t; },
            ptn::is<MulN>(ptn::has<&MulN::off, &MulN::f>($, $)) >>
                [&](int o, int f) { sum += o * f; },
            ptn::is<Scan>(ptn::has<&Scan::step>($)) >>
                [&](int s) { depth ^= s; });
  }
  return sum + depth;
}

PTN_PARITY_KERNEL parity::i64
                  hand_variant_large(const parity::Workload &w) {
  using namespace parity;
  i64 sum   = 0;
  int depth = 0;
  for (const Node &n : w.nodes) {
    switch (n.index()) {
    case 0: {
      const int k = std::get_if<Add>(&n)->n;
      if (k > 0)
        sum += k;
      else
        sum -= k;
      break;
    }
    case 1:
      sum -= 2 * std::get_if<Sub>(&n)->n;
      break;
    case 2: {
      const int k = std::get_if<Move>(&n)->n;
      if (k == 0)
        sum += 100;
      else
        depth += k;
      break;
    }
    case 3:
      sum = 0;
      break;
    case 4:
      sum += depth;
      break;
    case 5:
      --depth;
      break;
    case 6:
      sum += std::get_if<Loop>(&n)->target * 3;
      break;
    case 7:
      sum -= std::get_if<End>(&n)->target;
      break;
    case 8: {
      const MulN &m = *std::get_if<MulN>(&n);
      sum += m.off * m.f;
      break;
    }
    case 9:
      depth ^= std::get_if<Scan>(&n)->step;
      break;
    default:
      break;
    }
  }
  return sum + depth;
}

// An owned variant: each node is a copy the match owns.
PTN_PARITY_KERNEL parity::i64
                  ptn_variant_owned(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const Small &v : w.smalls) {
    ptn::match(Small(v))
        | on(
            ptn::is<int>($) >> [&](int x) { sum += x; },
            ptn::is<double>($) >>
                [&](double d) { sum += static_cast<i64>(d); },
            ptn::is<std::string>($) >>
                [&](std::string s) {
                  sum += static_cast<i64>(s.size());
                });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_variant_owned(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const Small &v : w.smalls) {
    Small copy(v);
    switch (copy.index()) {
    case 0:
      sum += *std::get_if<0>(&copy);
      break;
    case 1:
      sum += static_cast<i64>(*std::get_if<1>(&copy));
      break;
    case 2: {
      std::string s = std::move(*std::get_if<2>(&copy));
      sum += static_cast<i64>(s.size());
      break;
    }
    default:
      break;
    }
  }
  return sum;
}

// --- 14-15. Optionals and members
// ---------------------------------------

PTN_PARITY_KERNEL parity::i64
                  ptn_optional(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const std::optional<int> &o : w.maybes) {
    ptn::match(o)
        | on(
            ptn::some(0) >> [&] { sum += 7; },
            ptn::some($) >> [&](int x) { sum += x; },
            ptn::none >> [&] { sum -= 1; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_optional(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const std::optional<int> &o : w.maybes) {
    if (!o)
      sum -= 1;
    else if (*o == 0)
      sum += 7;
    else
      sum += *o;
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  ptn_structural(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const Point &p : w.points) {
    ptn::match(p)
        | on(
            ptn::has<&Point::x, &Point::y>(0, 0) >>
                [&] { sum += 1; },
            ptn::has<&Point::x, &Point::y>(0, $) >>
                [&](int y) { sum += y; },
            ptn::has<&Point::x, &Point::y>($, 0) >>
                [&](int x) { sum -= x; },
            ptn::has<&Point::x, &Point::y>($, $) >>
                [&](int x, int y) { sum += x * y; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_structural(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const Point &p : w.points) {
    if (p.x == 0 && p.y == 0)
      sum += 1;
    else if (p.x == 0)
      sum += p.y;
    else if (p.y == 0)
      sum -= p.x;
    else
      sum += p.x * p.y;
  }
  return sum;
}

// --- 16-17. Several subjects
// ----------------------------------------------

PTN_PARITY_KERNEL parity::i64
                  ptn_tuple_ints(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const auto &[a, b] : w.pairs) {
    ptn::match(a, b)
        | on(
            ptn::tup(0, 0) >> [&] { sum += 1; },
            ptn::tup(0, $) >> [&](int y) { sum += y; },
            ptn::tup($, 0) >> [&](int x) { sum -= x; },
            ptn::tup($, $) >> [&](int x, int y) { sum += x * y; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_tuple_ints(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const auto &[a, b] : w.pairs) {
    if (a == 0 && b == 0)
      sum += 1;
    else if (a == 0)
      sum += b;
    else if (b == 0)
      sum -= a;
    else
      sum += a * b;
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  ptn_tuple_variants(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const auto &[l, r] : w.abc_pairs) {
    ptn::match(l, r)
        | on(
            ptn::tup(ptn::is<Add>(ptn::has<&Add::n>($)),
                     ptn::is<Add>(ptn::has<&Add::n>($)))
                >> [&](int a, int b) { sum += a + b; },
            ptn::tup(ptn::is<Add>, ptn::is<Sub>) >>
                [&] { sum -= 1; },
            ptn::tup(ptn::is<Sub>(ptn::has<&Sub::n>($)),
                     ptn::is<Sub>)
                >> [&](int a) { sum -= a; },
            ptn::tup(ptn::is<Move>, _) >> [&] { sum += 3; },
            ptn::tup(_, ptn::is<Move>(ptn::has<&Move::n>($))) >>
                [&](int b) { sum ^= b; },
            _ >> [&] { sum += 2; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_tuple_variants(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const auto &[l, r] : w.abc_pairs) {
    switch (l.index() * 3 + r.index()) {
    case 0: // Add, Add
      sum += std::get_if<Add>(&l)->n + std::get_if<Add>(&r)->n;
      break;
    case 1: // Add, Sub
      sum -= 1;
      break;
    case 4: // Sub, Sub
      sum -= std::get_if<Sub>(&l)->n;
      break;
    case 6:
    case 7:
    case 8: // Move, _
      sum += 3;
      break;
    case 2:
    case 5: // _, Move
      sum ^= std::get_if<Move>(&r)->n;
      break;
    default:
      sum += 2;
      break;
    }
  }
  return sum;
}

// A peephole pass over adjacent IR nodes: ten alternatives each,
// rules on pairs (#210).
PTN_PARITY_KERNEL parity::i64
                  ptn_tuple_nodes(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (std::size_t i = 0; i + 1 < w.nodes.size(); ++i) {
    const Node &prev = w.nodes[i];
    const Node &next = w.nodes[i + 1];
    ptn::match(prev, next)
        | on(
            ptn::tup(ptn::is<Zero>, ptn::is<Zero>) >>
                [&] { sum += 1; },
            ptn::tup(ptn::is<Add>(ptn::has<&Add::n>($)),
                     ptn::is<Add>(ptn::has<&Add::n>($)))
                >> [&](int a, int b) { sum += a + b; },
            ptn::tup(ptn::is<Add>(ptn::has<&Add::n>($)),
                     ptn::is<Sub>(ptn::has<&Sub::n>($)))
                >> [&](int a, int b) { sum += a - b; },
            ptn::tup(ptn::is<Move>(ptn::has<&Move::n>($)),
                     ptn::is<Move>(ptn::has<&Move::n>($)))
                >> [&](int a, int b) { sum += a * b; },
            ptn::tup(ptn::is<Loop>, ptn::is<End>) >>
                [&] { sum -= 7; },
            ptn::tup(ptn::is<Out>, _) >> [&] { sum ^= 3; },
            ptn::tup(_, ptn::is<In>) >> [&] { sum += 2; },
            _ >> [] {});
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_tuple_nodes(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (std::size_t i = 0; i + 1 < w.nodes.size(); ++i) {
    const Node &prev = w.nodes[i];
    const Node &next = w.nodes[i + 1];
    const bool  in = std::holds_alternative<In>(next);
    switch (prev.index()) {
    case 3: // Zero
      if (std::holds_alternative<Zero>(next))
        sum += 1;
      else if (in)
        sum += 2;
      break;
    case 0: { // Add
      const int a = std::get_if<Add>(&prev)->n;
      if (const Add *b = std::get_if<Add>(&next))
        sum += a + b->n;
      else if (const Sub *c = std::get_if<Sub>(&next))
        sum += a - c->n;
      else if (in)
        sum += 2;
      break;
    }
    case 2: // Move
      if (const Move *b = std::get_if<Move>(&next))
        sum += std::get_if<Move>(&prev)->n * b->n;
      else if (in)
        sum += 2;
      break;
    case 6: // Loop
      if (std::holds_alternative<End>(next))
        sum -= 7;
      else if (in)
        sum += 2;
      break;
    case 4: // Out
      sum ^= 3;
      break;
    default:
      if (in)
        sum += 2;
      break;
    }
  }
  return sum;
}

// --- 18. A value split across cases inside a variant
// ----------------------

PTN_PARITY_KERNEL parity::i64
                  ptn_nested_enum(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const OpOrName &v : w.op_or_names) {
    ptn::match(v)
        | on(
            ptn::is<Op>(ptn::eq<Op::Inc>) >> [&] { sum += 1; },
            ptn::is<Op>(ptn::eq<Op::Dec>) >> [&] { sum -= 1; },
            ptn::is<Op>(ptn::eq<Op::Left> || ptn::eq<Op::Right>) >>
                [&] { sum *= 3; },
            ptn::is<Op>(ptn::eq<Op::Zero>) >> [&] { sum = 0; },
            ptn::is<Op>(ptn::eq<Op::Mul>) >> [&] { sum += 7; },
            ptn::is<Op>(ptn::eq<Op::Jz> || ptn::eq<Op::Jnz>) >>
                [&] { sum ^= 5; },
            ptn::is<std::string>($) >>
                [&](const std::string &s) {
                  sum += static_cast<i64>(s.size());
                });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_nested_enum(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (const OpOrName &v : w.op_or_names) {
    if (const Op *op = std::get_if<Op>(&v)) {
      switch (*op) {
      case Op::Inc:
        sum += 1;
        break;
      case Op::Dec:
        sum -= 1;
        break;
      case Op::Left:
      case Op::Right:
        sum *= 3;
        break;
      case Op::Zero:
        sum = 0;
        break;
      case Op::Mul:
        sum += 7;
        break;
      case Op::Jz:
      case Op::Jnz:
        sum ^= 5;
        break;
      }
    }
    else {
      sum += static_cast<i64>(std::get_if<std::string>(&v)->size());
    }
  }
  return sum;
}

// --- 19. Strings
// ---------------------------------------------------------

PTN_PARITY_KERNEL parity::i64
                  ptn_strings(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (std::string_view word : w.words) {
    ptn::match(word)
        | on(
            ptn::eq<>(std::string_view("add")) >> [&] { sum += 1; },
            ptn::eq<>(std::string_view("sub")) >> [&] { sum -= 1; },
            ptn::eq<>(std::string_view("mul")) >> [&] { sum *= 2; },
            ptn::eq<>(std::string_view("load")) >> [&] { sum += 4; },
            ptn::eq<>(std::string_view("store")) >>
                [&] { sum ^= 9; },
            _ >> [&] { sum += 7; });
  }
  return sum;
}

PTN_PARITY_KERNEL parity::i64
                  hand_strings(const parity::Workload &w) {
  using namespace parity;
  i64 sum = 0;
  for (std::string_view word : w.words) {
    if (word == "add")
      sum += 1;
    else if (word == "sub")
      sum -= 1;
    else if (word == "mul")
      sum *= 2;
    else if (word == "load")
      sum += 4;
    else if (word == "store")
      sum ^= 9;
    else
      sum += 7;
  }
  return sum;
}

// Each scenario: its name, the Patternia kernel and the hand-written
// one it is compared with. A complete enumeration match without `_`
// throws ptn::bad_domain for a value that is no enumerator, so it is
// compared with a switch that checks the value too.
#define PTN_PARITY_SCENARIOS(X)                                     \
  X(literal_values, ptn_literal_values, hand_literal_values)        \
  X(vm_byte, ptn_vm_byte, hand_vm_byte)                             \
  X(vm_byte_owned, ptn_vm_byte_owned, hand_vm_byte)                 \
  X(vm_enum_exhaustive, ptn_vm_enum_exhaustive, hand_vm_on_domain)  \
  X(vm_on_domain, ptn_vm_on_domain, hand_vm_on_domain)              \
  X(vm_hoisted, ptn_vm_hoisted, hand_vm_on_domain)                  \
  X(vm_cold, ptn_vm_cold, hand_vm_cold)                             \
  X(vm_outlined, ptn_vm_outlined, hand_vm_outlined)                 \
  X(within, ptn_within, hand_within)                                \
  X(ranges, ptn_ranges, hand_intervals)                             \
  X(guards, ptn_guards, hand_intervals)                             \
  X(variant_small, ptn_variant_small, hand_variant_small)           \
  X(variant_large, ptn_variant_large, hand_variant_large)           \
  X(variant_owned, ptn_variant_owned, hand_variant_owned)           \
  X(optional, ptn_optional, hand_optional)                          \
  X(structural, ptn_structural, hand_structural)                    \
  X(tuple_ints, ptn_tuple_ints, hand_tuple_ints)                    \
  X(tuple_variants, ptn_tuple_variants, hand_tuple_variants)        \
  X(tuple_nodes, ptn_tuple_nodes, hand_tuple_nodes)                 \
  X(nested_enum, ptn_nested_enum, hand_nested_enum)                 \
  X(strings, ptn_strings, hand_strings)
