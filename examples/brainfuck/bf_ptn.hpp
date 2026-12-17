#pragma once

// Header-only Brainfuck compiler implemented with Patternia 1.0.
// Passes:
//   1. Lexer & Parser (line:col diagnostics)
//   2. Optimizer (-O1: RLE, Clear, Set, Scan, odd-step MulAdd,
//   AddAt, PrintStr merge, dead loops)
//   3. Partial Evaluator & Trailing Dead-Store Elimination (-O2:
//   folds static programs to PrintStr)
//   4. Static Linter (5 warning kinds)
//   5. IR Dumper, C Codegen, Bytecode Compiler & VM

#include "bf_common.hpp"
#include "ptn/patternia.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace bf::ptn_impl {

  using namespace ptn::unqualified;
  using ptn::eq;
  using ptn::has;
  using ptn::is;
  using ptn::none;
  using ptn::range;
  using ptn::some;
  using ptn::tup;

  // Reusable structural and composite patterns.
  inline constexpr auto add_op  = has<&Add::delta>;
  inline constexpr auto set_op  = has<&Set::value>;
  inline constexpr auto move_op = has<&Move::offset>;
  inline constexpr auto
      addat_op                  = has<&AddAt::offset, &AddAt::delta>;
  inline constexpr auto scan_op = has<&Scan::step>;
  inline constexpr auto mul_op  = has<&MulAdd::terms>;
  inline constexpr auto print_op = has<&PrintStr::text>;
  inline constexpr auto loop_op  = has<&Loop::body>;
  inline constexpr auto
      term_op = has<&MulTerm::offset, &MulTerm::factor>;

  inline constexpr auto zero_after = is<Clear> || is<MulAdd>
                                     || is<Loop> || is<Scan>
                                     || is<Set>(set_op(0));
  inline constexpr auto zero_noop = is<Clear> || is<Loop>
                                    || is<MulAdd> || is<Scan>;
  inline constexpr auto pure_state_op = is<Add> || is<Set>
                                        || is<Move> || is<AddAt>
                                        || is<Clear> || is<MulAdd>;

  // --- 1. Lexer ---

  inline std::optional<Token> lex_char(char c) {
    return ptn::match<std::optional<Token>>(c)
           | on(eq<'+'> >> Token::Inc,
                eq<'-'> >> Token::Dec,
                eq<'>'> >> Token::Right,
                eq<'<'> >> Token::Left,
                eq<'.'> >> Token::Out,
                eq<','> >> Token::In,
                eq<'['> >> Token::LoopOpen,
                eq<']'> >> Token::LoopClose,
                _ >> std::nullopt);
  }

  inline std::vector<LocatedToken> tokenize(std::string_view src) {
    std::vector<LocatedToken> tokens;
    std::size_t               line = 1;
    std::size_t               col  = 1;
    for (char c : src) {
      if (auto tok = lex_char(c))
        tokens.push_back({*tok, {line, col}});
      if (c == '\n') {
        ++line;
        col = 1;
      }
      else {
        ++col;
      }
    }
    return tokens;
  }

  // --- 2. Parser ---

  inline ParseResult parse(const std::vector<LocatedToken> &tokens) {
    struct Frame {
      SourceLoc open_loc;
      Block     block;
    };
    std::vector<Frame> stack;
    stack.push_back({{1, 1}, {}});

    for (const auto &tok : tokens) {
      switch (tok.kind) {
      case Token::Inc:
        stack.back().block.ops.push_back(Add{1});
        break;
      case Token::Dec:
        stack.back().block.ops.push_back(Add{-1});
        break;
      case Token::Right:
        stack.back().block.ops.push_back(Move{1});
        break;
      case Token::Left:
        stack.back().block.ops.push_back(Move{-1});
        break;
      case Token::Out:
        stack.back().block.ops.push_back(Out{});
        break;
      case Token::In:
        stack.back().block.ops.push_back(In{});
        break;
      case Token::LoopOpen:
        stack.push_back({tok.loc, {}});
        break;
      case Token::LoopClose: {
        if (stack.size() == 1)
          return CompileError{tok.loc, "unmatched ']'"};
        auto body = std::make_unique<Block>(
            std::move(stack.back().block));
        stack.pop_back();
        stack.back().block.ops.push_back(Loop{std::move(body)});
        break;
      }
      }
    }

    if (stack.size() > 1)
      return CompileError{stack.back().open_loc, "unclosed '['"};
    return std::move(stack.back().block);
  }

  // --- 3. Deep Clone Helper ---

  inline Node clone_node(const Node &raw);

  inline Block clone_block(const Block &in) {
    Block out;
    out.ops.reserve(in.ops.size());
    for (const auto &n : in.ops)
      out.ops.push_back(clone_node(n));
    return out;
  }

  inline Node clone_node(const Node &raw) {
    return ptn::match<Node>(raw)
           | on(
               $(is<Add>) >> _,
               $(is<Set>) >> _,
               $(is<Move>) >> _,
               $(is<AddAt>) >> _,
               is<Clear> >> Clear{},
               $(is<Scan>) >> _,
               $(is<MulAdd>) >> _,
               is<Out> >> Out{},
               is<In> >> In{},
               $(is<PrintStr>) >> _,
               is<Loop>(loop_op($)) >>
                   [](const std::unique_ptr<Block> &body) {
                     return Loop{std::make_unique<Block>(
                         clone_block(*body))};
                   });
  }

  // --- 4. Peephole Optimizer (-O1) ---

  struct Keep {};
  struct Cancel {};
  struct DropNext {};
  struct Replace {
    Node node;
  };
  using FoldResult = std::variant<Keep, Cancel, DropNext, Replace>;

  inline bool is_zero_noop(const Node &n) {
    return ptn::match(n) | on(zero_noop >> true, _ >> false);
  }

  inline std::optional<Node> analyze_mul_loop(const Block &body) {
    int                cur = 0;
    std::map<int, int> deltas;
    for (const auto &op : body.ops) {
      bool ok = ptn::match(op)
                | on(
                    is<Add>(add_op($)) >>
                        [&](int d) {
                          deltas[cur] += d;
                          return true;
                        },
                    is<Move>(move_op($)) >>
                        [&](int o) {
                          cur += o;
                          return true;
                        },
                    is<AddAt>(addat_op($, $)) >>
                        [&](int off, int d) {
                          deltas[cur + off] += d;
                          return true;
                        },
                    _ >> false);
      if (!ok)
        return std::nullopt;
    }
    int d0 = deltas[0] & 0xff;
    if (cur != 0 || (d0 & 1) == 0)
      return std::nullopt;

    int                  mult = (-mod256_inv(d0)) & 0xff;
    std::vector<MulTerm> terms;
    for (const auto &[off, d] : deltas) {
      if (off == 0)
        continue;
      int factor = static_cast<std::int8_t>(
          static_cast<std::uint8_t>((d * mult) & 0xff));
      if (factor != 0)
        terms.push_back({off, factor});
    }
    if (terms.empty())
      return Clear{};
    return MulAdd{std::move(terms)};
  }

  inline Node optimize_loop(Block opt) {
    if (opt.ops.size() == 1) {
      auto single = ptn::match<std::optional<Node>>(opt.ops[0])
                    | on(
                        is<Add>(add_op($[_ % 2 != 0])) >>
                            []() -> Node { return Clear{}; },
                        is<Move>(move_op($)) >>
                            [](int k) -> Node { return Scan{k}; },
                        _ >> std::nullopt);
      if (single)
        return std::move(*single);
    }
    if (auto mul = analyze_mul_loop(opt))
      return std::move(*mul);
    return Loop{std::make_unique<Block>(std::move(opt))};
  }

  inline FoldResult fold_pair(const Node &prev, const Node &next) {
    auto cancels          = [](int a, int b) { return a + b == 0; };
    auto same_off_cancels = [](int o1, int d1, int o2, int d2) {
      return o1 == o2 && d1 + d2 == 0;
    };
    auto same_off = [](int o1, int, int o2, int) {
      return o1 == o2;
    };

    return ptn::match<FoldResult>(prev, next)
           | on(
               tup(zero_after, zero_noop) >> DropNext{},
               tup(is<Add>(add_op($)), is<Add>(add_op($)))[cancels]
                   >> Cancel{},
               tup(is<Add>(add_op($)), is<Add>(add_op($))) >>
                   [](int a, int b) -> FoldResult {
                 return Replace{Add{a + b}};
               },
               tup(is<Move>(move_op($)),
                   is<Move>(move_op($)))[cancels]
                   >> Cancel{},
               tup(is<Move>(move_op($)), is<Move>(move_op($))) >>
                   [](int a, int b) -> FoldResult {
                 return Replace{Move{a + b}};
               },
               tup(is<Add> || is<Set>, is<Clear>) >>
                   []() -> FoldResult { return Replace{Clear{}}; },
               tup(is<Add> || is<Set> || is<Clear>, $(is<Set>)) >>
                   [](Set s) -> FoldResult { return Replace{s}; },
               tup(is<Clear>, is<Add>(add_op($))) >>
                   [](int d) -> FoldResult {
                 return Replace{Set{static_cast<std::uint8_t>(d)}};
               },
               tup(is<Set>(set_op($)), is<Add>(add_op($))) >>
                   [](std::uint8_t v, int d) -> FoldResult {
                 return Replace{
                     Set{static_cast<std::uint8_t>(v + d)}};
               },
               tup(is<AddAt>(addat_op($, $)),
                   is<AddAt>(addat_op($, $)))[same_off_cancels]
                   >> Cancel{},
               tup(is<AddAt>(addat_op($, $)),
                   is<AddAt>(addat_op($, $)))[same_off]
                   >> [](int o1, int d1, int, int d2) -> FoldResult {
                 return Replace{AddAt{o1, d1 + d2}};
               },
               tup(is<PrintStr>(print_op($)),
                   is<PrintStr>(print_op($)))
                   >> [](const std::string &a,
                         const std::string &b) -> FoldResult {
                 return Replace{PrintStr{a + b}};
               },
               _ >> Keep{});
  }

  inline std::optional<Node>
  fold_triple(const Node &a, const Node &b, const Node &c) {
    auto balanced3 = [](int k1, int, int k2) {
      return k1 + k2 == 0;
    };
    auto balanced4 = [](int k1, int, int, int k2) {
      return k1 + k2 == 0;
    };

    return ptn::match<std::optional<Node>>(a, b, c)
           | on(
               tup(is<Move>(move_op($)),
                   is<Add>(add_op($)),
                   is<Move>(move_op($)))[balanced3]
                   >> [](int k1, int d, int) -> Node {
                 return AddAt{k1, d};
               },
               tup(is<Move>(move_op($)),
                   is<AddAt>(addat_op($, $)),
                   is<Move>(move_op($)))[balanced4]
                   >> [](int k1, int off, int d, int) -> Node {
                 return k1 + off == 0 ? Node{Add{d}}
                                      : Node{AddAt{k1 + off, d}};
               },
               _ >> std::nullopt);
  }

  inline Block optimize(const Block &in, bool top_level = false) {
    Block out;
    auto  push_folded = [&](Node node) {
      while (true) {
        if (out.ops.empty()) {
          if (top_level && is_zero_noop(node))
            return;
          out.ops.push_back(std::move(node));
          return;
        }

        if (out.ops.size() >= 2) {
          if (auto tri = fold_triple(out.ops[out.ops.size() - 2],
                                     out.ops.back(),
                                     node)) {
            out.ops.pop_back();
            out.ops.pop_back();
            node = std::move(*tri);
            continue;
          }
        }

        bool done = ptn::match(fold_pair(out.ops.back(), node))
                    | on(
                        is<Keep> >>
                            [&] {
                              out.ops.push_back(std::move(node));
                              return true;
                            },
                        is<DropNext> >> true,
                        is<Cancel> >>
                            [&] {
                              out.ops.pop_back();
                              return true;
                            },
                        $(is<Replace>) >>
                            [&](Replace rep) {
                              out.ops.pop_back();
                              node = std::move(rep.node);
                              return false;
                            });
        if (done)
          return;
      }
    };

    for (const auto &raw : in.ops) {
      Node node = ptn::match<Node>(raw)
                  | on(
                      is<Loop>(loop_op($)) >>
                          [](const std::unique_ptr<Block> &body) {
                            return optimize_loop(
                                optimize(*body, false));
                          },
                      $ >>
                          [](const Node &n) {
                            return clone_node(n);
                          });
      push_folded(std::move(node));
    }
    return out;
  }

  // --- 5. Partial Evaluator & Trailing Dead-Store Elimination (-O2)
  // ---

  struct EvalState {
    std::vector<std::optional<std::uint8_t>> cells;
    std::optional<std::size_t>               dp = 0;
    std::string                              pending_out;
    std::size_t                              budget = 200000;

    EvalState() : cells(256, std::uint8_t{0}) {
    }

    std::optional<std::uint8_t> &cell_at(std::size_t idx) {
      if (idx >= cells.size())
        cells.resize(idx + 64, std::uint8_t{0});
      return cells[idx];
    }
  };

  inline bool eval_block_static(const Block &block, EvalState &st) {
    for (const auto &node : block.ops) {
      if (st.budget == 0 || !st.dp)
        return false;
      --st.budget;
      std::size_t pos = *st.dp;

      bool ok =
          ptn::match(node)
          | on(
              is<Add>(add_op($)) >>
                  [&](int d) {
                    return ptn::match(st.cell_at(pos))
                           | on(
                               some($) >>
                                   [&](std::uint8_t v) {
                                     st.cell_at(pos) = static_cast<
                                         std::uint8_t>(v + d);
                                     return true;
                                   },
                               none >> false);
                  },
              is<Set>(set_op($)) >>
                  [&](std::uint8_t v) {
                    st.cell_at(pos) = v;
                    return true;
                  },
              is<Move>(move_op($)) >>
                  [&](int o) {
                    std::ptrdiff_t
                        next = static_cast<std::ptrdiff_t>(pos) + o;
                    if (next < 0)
                      return false;
                    st.dp = static_cast<std::size_t>(next);
                    return true;
                  },
              is<AddAt>(addat_op($, $)) >>
                  [&](int off, int d) {
                    std::ptrdiff_t dst = static_cast<std::ptrdiff_t>(
                                             pos)
                                         + off;
                    if (dst < 0)
                      return false;
                    auto &cell = st.cell_at(
                        static_cast<std::size_t>(dst));
                    return ptn::match(cell)
                           | on(
                               some($) >>
                                   [&](std::uint8_t v) {
                                     cell = static_cast<
                                         std::uint8_t>(v + d);
                                     return true;
                                   },
                               none >> false);
                  },
              is<Clear> >>
                  [&] {
                    st.cell_at(pos) = 0;
                    return true;
                  },
              is<Scan>(scan_op($)) >>
                  [&](int step) {
                    std::ptrdiff_t p = static_cast<std::ptrdiff_t>(
                        pos);
                    while (true) {
                      if (st.budget == 0 || p < 0)
                        return false;
                      --st.budget;
                      int action = ptn::match(st.cell_at(
                                       static_cast<std::size_t>(p)))
                                   | on(some(0) >> 0,
                                        some(_) >> 1,
                                        none >> -1);
                      if (action < 0)
                        return false;
                      if (action == 0)
                        break;
                      p += step;
                    }
                    st.dp = static_cast<std::size_t>(p);
                    return true;
                  },
              is<MulAdd>(mul_op($)) >>
                  [&](const std::vector<MulTerm> &terms) {
                    return ptn::match(st.cell_at(pos))
                           | on(
                               some(0) >> true,
                               some($) >>
                                   [&](std::uint8_t src) {
                                     for (const auto &t : terms) {
                                       std::ptrdiff_t
                                           dst = static_cast<
                                                     std::ptrdiff_t>(
                                                     pos)
                                                 + t.offset;
                                       if (dst < 0)
                                         return false;
                                       auto &cell = st.cell_at(
                                           static_cast<std::size_t>(
                                               dst));
                                       bool applied =
                                           ptn::match(cell)
                                           | on(
                                               some($) >>
                                                   [&](std::uint8_t
                                                           v) {
                                                     cell = static_cast<
                                                         std::
                                                             uint8_t>(
                                                         v
                                                         + src * t.factor);
                                                     return true;
                                                   },
                                               none >> false);
                                       if (!applied)
                                         return false;
                                     }
                                     st.cell_at(pos) = 0;
                                     return true;
                                   },
                               none >> false);
                  },
              is<Out> >>
                  [&] {
                    return ptn::match(st.cell_at(pos))
                           | on(
                               some($) >>
                                   [&](std::uint8_t v) {
                                     st.pending_out.push_back(
                                         static_cast<char>(v));
                                     return true;
                                   },
                               none >> false);
                  },
              is<PrintStr>(print_op($)) >>
                  [&](const std::string &s) {
                    st.pending_out += s;
                    return true;
                  },
              is<In> >> false,
              is<Loop>(loop_op($)) >>
                  [&](const std::unique_ptr<Block> &body) {
                    while (true) {
                      if (!st.dp)
                        return false;
                      int action = ptn::match(st.cell_at(*st.dp))
                                   | on(some(0) >> 0,
                                        some(_) >> 1,
                                        none >> -1);
                      if (action < 0)
                        return false;
                      if (action == 0)
                        return true;
                      if (!eval_block_static(*body, st))
                        return false;
                    }
                  });
      if (!ok)
        return false;
    }
    return true;
  }

  inline Block partial_eval(const Block &in) {
    EvalState st;
    Block     out;
    bool      materialized = false;

    auto flush_state = [&] {
      if (!st.pending_out.empty()) {
        out.ops.push_back(PrintStr{std::move(st.pending_out)});
        st.pending_out.clear();
      }
      std::size_t cur = 0;
      for (std::size_t i = 0; i < st.cells.size(); ++i) {
        ptn::match(st.cells[i])
            | on(
                some(range<1, 256>) >>
                    [&] {
                      if (i != cur) {
                        out.ops.push_back(
                            Move{static_cast<int>(i)
                                 - static_cast<int>(cur)});
                        cur = i;
                      }
                      out.ops.push_back(Set{*st.cells[i]});
                    },
                _ >> [] {});
      }
      if (st.dp && *st.dp != cur)
        out.ops.push_back(
            Move{static_cast<int>(*st.dp) - static_cast<int>(cur)});
      materialized = true;
    };

    for (const auto &node : in.ops) {
      if (materialized) {
        out.ops.push_back(clone_node(node));
        continue;
      }
      EvalState saved = st;
      Block     single;
      single.ops.push_back(clone_node(node));
      if (!eval_block_static(single, st)) {
        st = std::move(saved);
        flush_state();
        out.ops.push_back(clone_node(node));
      }
    }

    if (!materialized && !st.pending_out.empty())
      out.ops.push_back(PrintStr{std::move(st.pending_out)});
    return out;
  }

  inline void strip_trailing_dead(Block &prog) {
    while (!prog.ops.empty()) {
      bool dead = ptn::match(prog.ops.back())
                  | on(pure_state_op >> true, _ >> false);
      if (!dead)
        break;
      prog.ops.pop_back();
    }
  }

  // --- 6. Static Linter ---

  inline const char *format_warning(WarningKind kind) {
    return ptn::match(kind)
           | on(
               eq<WarningKind::
                       DeadLeadingLoop> >> "leading loop is dead "
                                           "code (tape starts at 0)",
               eq<WarningKind::
                       DeadAfterZero> >> "loop after "
                                         "guaranteed-zero cell is "
                                         "unreachable",
               eq<WarningKind::
                       InfiniteEmptyLoop> >> "empty loop '[]' never "
                                             "terminates if entered",
               eq<WarningKind::
                       ConstantInfiniteLoop> >> "non-zero constant "
                                                "followed by empty "
                                                "loop is an "
                                                "infinite loop",
               eq<WarningKind::
                       SelfCancellingOps> >> "adjacent operations "
                                             "cancel each other "
                                             "out");
  }

  inline void lint_block(const Block          &block,
                         bool                  top_level,
                         std::vector<Warning> &out) {
    auto is_empty_body = [](const std::unique_ptr<Block> &b) {
      return b->ops.empty();
    };
    auto cancels = [](int a, int b) { return a + b == 0; };

    for (std::size_t i = 0; i < block.ops.size(); ++i) {
      const Node &cur = block.ops[i];
      if (top_level && i == 0) {
        ptn::match(cur)
            | on(
                is<Loop> >>
                    [&] {
                      out.push_back(
                          {WarningKind::DeadLeadingLoop, i});
                    },
                _ >> [] {});
      }

      ptn::match(cur)
          | on(
              is<Loop>(loop_op($[is_empty_body])) >>
                  [&] {
                    out.push_back(
                        {WarningKind::InfiniteEmptyLoop, i});
                  },
              is<Loop>(loop_op($)) >>
                  [&](const std::unique_ptr<Block> &body) {
                    lint_block(*body, false, out);
                  },
              _ >> [] {});

      if (i == 0)
        continue;

      auto pair_warn = ptn::match<std::optional<WarningKind>>(
                           block.ops[i - 1], cur)
                       | on(tup(zero_after, is<Loop>)
                                >> WarningKind::DeadAfterZero,
                            tup(is<Set>(set_op(range<1, 256>)),
                                is<Loop>(loop_op($[is_empty_body])))
                                >> WarningKind::ConstantInfiniteLoop,
                            tup(is<Add>(add_op($[_ != 0])),
                                is<Loop>(loop_op($[is_empty_body])))
                                >> WarningKind::ConstantInfiniteLoop,
                            tup(is<Add>(add_op($)),
                                is<Add>(add_op($)))[cancels]
                                >> WarningKind::SelfCancellingOps,
                            tup(is<Move>(move_op($)),
                                is<Move>(move_op($)))[cancels]
                                >> WarningKind::SelfCancellingOps,
                            _ >> std::nullopt);
      if (pair_warn)
        out.push_back({*pair_warn, i});
    }
  }

  inline std::vector<Warning> analyze_warnings(const Block &prog) {
    std::vector<Warning> warnings;
    lint_block(prog, true, warnings);
    return warnings;
  }

  // --- 7. IR Dumper ---

  inline void
  dump_block(const Block &block, int indent, std::string &out) {
    std::string pad(static_cast<std::size_t>(indent) * 2, ' ');
    for (const auto &node : block.ops) {
      ptn::match(node)
          | on(
              is<Add>(add_op($)) >>
                  [&](int d) {
                    out += pad + "add " + (d > 0 ? "+" : "")
                           + std::to_string(d) + "\n";
                  },
              is<Set>(set_op($)) >>
                  [&](std::uint8_t v) {
                    out += pad + "set " + std::to_string(v) + "\n";
                  },
              is<Move>(move_op($)) >>
                  [&](int o) {
                    out += pad + "move " + (o > 0 ? "+" : "")
                           + std::to_string(o) + "\n";
                  },
              is<AddAt>(addat_op($, $)) >>
                  [&](int off, int d) {
                    out += pad + "add_at [" + (off >= 0 ? "+" : "")
                           + std::to_string(off) + "] "
                           + (d > 0 ? "+" : "") + std::to_string(d)
                           + "\n";
                  },
              is<Clear> >> [&] { out += pad + "clear\n"; },
              is<Scan>(scan_op($)) >>
                  [&](int s) {
                    out += pad + "scan " + (s > 0 ? "+" : "")
                           + std::to_string(s) + "\n";
                  },
              is<MulAdd>(mul_op($)) >>
                  [&](const std::vector<MulTerm> &terms) {
                    out += pad + "mul_add";
                    for (const auto &t : terms) {
                      out += " ["
                             + std::string(t.offset >= 0 ? "+" : "")
                             + std::to_string(t.offset)
                             + "]*=" + std::to_string(t.factor);
                    }
                    out += "\n";
                  },
              is<Out> >> [&] { out += pad + "out\n"; },
              is<In> >> [&] { out += pad + "in\n"; },
              is<PrintStr>(print_op($)) >>
                  [&](const std::string &s) {
                    out += pad + "print \"" + escape_c_string(s)
                           + "\"\n";
                  },
              is<Loop>(loop_op($)) >>
                  [&](const std::unique_ptr<Block> &body) {
                    out += pad + "loop {\n";
                    dump_block(*body, indent + 1, out);
                    out += pad + "}\n";
                  });
    }
  }

  inline std::string dump_ir(const Block &prog) {
    std::string out;
    dump_block(prog, 0, out);
    return out;
  }

  // --- 8. C Code Generator ---

  inline const char *emit_in_stmt(EofMode eof) {
    return ptn::match(eof)
           | on(eq<EofMode::
                        Zero> >> "{ int ch = getchar(); *p = (ch == "
                                 "EOF) ? 0 : (unsigned char)ch; }\n",
                eq<EofMode::Neg1> >> "{ int ch = getchar(); *p = "
                                     "(ch == EOF) ? 255 : (unsigned "
                                     "char)ch; }\n",
                eq<EofMode::
                        Nop> >> "{ int ch = getchar(); if (ch != "
                                "EOF) *p = (unsigned char)ch; }\n");
  }

  inline void emit_block(const Block &block,
                         int          indent,
                         EofMode      eof,
                         std::string &out) {
    std::string pad(static_cast<std::size_t>(indent) * 2, ' ');
    for (const auto &node : block.ops) {
      ptn::match(node)
          | on(
              is<Add>(add_op(1)) >> [&] { out += pad + "++*p;\n"; },
              is<Add>(add_op(-1)) >> [&] { out += pad + "--*p;\n"; },
              is<Add>(add_op($[_ > 0])) >>
                  [&](int d) {
                    out += pad + "*p += " + std::to_string(d)
                           + ";\n";
                  },
              is<Add>(add_op($)) >>
                  [&](int d) {
                    out += pad + "*p -= " + std::to_string(-d)
                           + ";\n";
                  },
              is<Set>(set_op($)) >>
                  [&](std::uint8_t v) {
                    out += pad + "*p = " + std::to_string(v) + ";\n";
                  },
              is<Move>(move_op(1)) >> [&] { out += pad + "++p;\n"; },
              is<Move>(move_op(-1)) >>
                  [&] { out += pad + "--p;\n"; },
              is<Move>(move_op($[_ > 0])) >>
                  [&](int o) {
                    out += pad + "p += " + std::to_string(o) + ";\n";
                  },
              is<Move>(move_op($)) >>
                  [&](int o) {
                    out += pad + "p -= " + std::to_string(-o)
                           + ";\n";
                  },
              is<AddAt>(addat_op($, 1)) >>
                  [&](int off) {
                    out += pad + "++p[" + std::to_string(off)
                           + "];\n";
                  },
              is<AddAt>(addat_op($, -1)) >>
                  [&](int off) {
                    out += pad + "--p[" + std::to_string(off)
                           + "];\n";
                  },
              is<AddAt>(addat_op($, $[_ > 0])) >>
                  [&](int off, int d) {
                    out += pad + "p[" + std::to_string(off)
                           + "] += " + std::to_string(d) + ";\n";
                  },
              is<AddAt>(addat_op($, $)) >>
                  [&](int off, int d) {
                    out += pad + "p[" + std::to_string(off)
                           + "] -= " + std::to_string(-d) + ";\n";
                  },
              is<Clear> >> [&] { out += pad + "*p = 0;\n"; },
              is<Scan>(scan_op(1)) >>
                  [&] {
                    out += pad
                           + "p = (unsigned char *)memchr(p, 0, "
                             "(size_t)(tape + sizeof(tape) - p));\n";
                  },
              is<Scan>(scan_op(-1)) >>
                  [&] { out += pad + "while (*p) --p;\n"; },
              is<Scan>(scan_op($[_ > 0])) >>
                  [&](int s) {
                    out += pad + "while (*p) p += "
                           + std::to_string(s) + ";\n";
                  },
              is<Scan>(scan_op($)) >>
                  [&](int s) {
                    out += pad + "while (*p) p -= "
                           + std::to_string(-s) + ";\n";
                  },
              is<MulAdd>(mul_op($)) >>
                  [&](const std::vector<MulTerm> &terms) {
                    out += pad + "if (*p) {\n";
                    for (const auto &t : terms) {
                      ptn::match(t)
                          | on(
                              term_op($, 1) >>
                                  [&](int off) {
                                    out += pad + "  p["
                                           + std::to_string(off)
                                           + "] += *p;\n";
                                  },
                              term_op($, -1) >>
                                  [&](int off) {
                                    out += pad + "  p["
                                           + std::to_string(off)
                                           + "] -= *p;\n";
                                  },
                              term_op($, $[_ > 0]) >>
                                  [&](int off, int f) {
                                    out += pad + "  p["
                                           + std::to_string(off)
                                           + "] += (unsigned "
                                             "char)(*p * "
                                           + std::to_string(f)
                                           + ");\n";
                                  },
                              term_op($, $) >>
                                  [&](int off, int f) {
                                    out += pad + "  p["
                                           + std::to_string(off)
                                           + "] -= (unsigned "
                                             "char)(*p * "
                                           + std::to_string(-f)
                                           + ");\n";
                                  });
                    }
                    out += pad + "  *p = 0;\n" + pad + "}\n";
                  },
              is<Out> >> [&] { out += pad + "putchar(*p);\n"; },
              is<In> >> [&] { out += pad + emit_in_stmt(eof); },
              is<PrintStr>(print_op($)) >>
                  [&](const std::string &s) {
                    out += pad + "fputs(\"" + escape_c_string(s)
                           + "\", stdout);\n";
                  },
              is<Loop>(loop_op($)) >>
                  [&](const std::unique_ptr<Block> &body) {
                    out += pad + "while (*p) {\n";
                    emit_block(*body, indent + 1, eof, out);
                    out += pad + "}\n";
                  });
    }
  }

  inline std::string emit_c(const Block &prog,
                            EofMode      eof = EofMode::Zero) {
    std::string out = "#include <stdio.h>\n"
                      "#include <string.h>\n\n"
                      "int main(void) {\n"
                      "  unsigned char tape[30000] = {0};\n"
                      "  unsigned char *p = tape;\n"
                      "  (void)p;\n";
    emit_block(prog, 1, eof, out);
    out += "  return 0;\n}\n";
    return out;
  }

  // --- 9. Bytecode Compiler & VM ---

  inline void lower_block(const Block        &block,
                          std::vector<Instr> &code) {
    for (const auto &node : block.ops) {
      ptn::match(node)
          | on(
              is<Add>(add_op($)) >>
                  [&](int d) {
                    code.push_back(make_instr(Op::Add, d));
                  },
              is<Set>(set_op($)) >>
                  [&](std::uint8_t v) {
                    code.push_back(make_instr(Op::Set, v));
                  },
              is<Move>(move_op($)) >>
                  [&](int o) {
                    code.push_back(make_instr(Op::Move, o));
                  },
              is<AddAt>(addat_op($, $)) >>
                  [&](int off, int d) {
                    code.push_back(make_instr(Op::AddAt, off, d));
                  },
              is<Clear> >>
                  [&] { code.push_back(make_instr(Op::Clear)); },
              is<Scan>(scan_op($)) >>
                  [&](int s) {
                    code.push_back(make_instr(Op::Scan, s));
                  },
              is<MulAdd>(mul_op($)) >>
                  [&](const std::vector<MulTerm> &terms) {
                    for (const auto &t : terms)
                      code.push_back(make_instr(
                          Op::MulAdd, t.offset, t.factor));
                    code.push_back(make_instr(Op::Clear));
                  },
              is<Out> >>
                  [&] { code.push_back(make_instr(Op::Out)); },
              is<In> >> [&] { code.push_back(make_instr(Op::In)); },
              is<PrintStr>(print_op($)) >>
                  [&](const std::string &s) {
                    for (unsigned char ch : s)
                      code.push_back(make_instr(Op::PutChar, ch));
                  },
              is<Loop>(loop_op($)) >>
                  [&](const std::unique_ptr<Block> &body) {
                    int jz_idx = static_cast<int>(code.size());
                    code.push_back(make_instr(Op::Jz, 0));
                    lower_block(*body, code);
                    int jnz_idx = static_cast<int>(code.size());
                    code.push_back(make_instr(Op::Jnz, jz_idx));
                    code[static_cast<std::size_t>(jz_idx)]
                        .a = jnz_idx;
                  });
    }
  }

  inline std::vector<Instr> compile_bc(const Block &prog) {
    std::vector<Instr> code;
    lower_block(prog, code);
    return code;
  }

  inline std::string run_bc(const std::vector<Instr> &code,
                            std::string_view          input = {},
                            EofMode eof = EofMode::Zero) {
    std::vector<std::uint8_t> tape(30000, 0);
    auto                      ensure = [&](std::size_t idx) {
      if (idx >= tape.size())
        tape.resize(idx + 1024, 0);
    };

    std::size_t dp     = 0;
    std::size_t in_pos = 0;
    std::string output;

    for (std::size_t ip = 0; ip < code.size(); ++ip) {
      const Instr &ins = code[ip];
      ptn::match(ins.op)
          | on<Op>(
              eq<Op::Add> >>
                  [&] {
                    tape[dp] = static_cast<std::uint8_t>(tape[dp]
                                                         + ins.a);
                  },
              eq<Op::Set> >>
                  [&] {
                    tape[dp] = static_cast<std::uint8_t>(ins.a);
                  },
              eq<Op::Move> >>
                  [&] {
                    dp = static_cast<std::size_t>(
                        static_cast<std::ptrdiff_t>(dp) + ins.a);
                    ensure(dp);
                  },
              eq<Op::AddAt> >>
                  [&] {
                    auto dst = static_cast<std::size_t>(
                        static_cast<std::ptrdiff_t>(dp) + ins.a);
                    ensure(dst);
                    tape[dst] = static_cast<std::uint8_t>(tape[dst]
                                                          + ins.b);
                  },
              eq<Op::Clear> >> [&] { tape[dp] = 0; },
              eq<Op::Scan> >>
                  [&] {
                    while (tape[dp] != 0) {
                      dp = static_cast<std::size_t>(
                          static_cast<std::ptrdiff_t>(dp) + ins.a);
                      ensure(dp);
                    }
                  },
              eq<Op::MulAdd> >>
                  [&] {
                    if (tape[dp] != 0) {
                      auto dst = static_cast<std::size_t>(
                          static_cast<std::ptrdiff_t>(dp) + ins.a);
                      ensure(dst);
                      tape[dst] = static_cast<std::uint8_t>(
                          tape[dst] + tape[dp] * ins.b);
                    }
                  },
              eq<Op::Out> >>
                  [&] {
                    output.push_back(static_cast<char>(tape[dp]));
                  },
              eq<Op::In> >>
                  [&] {
                    if (in_pos < input.size()) {
                      tape[dp] = static_cast<std::uint8_t>(
                          input[in_pos++]);
                    }
                    else {
                      ptn::match(eof)
                          | on(
                              eq<EofMode::Zero> >>
                                  [&] { tape[dp] = 0; },
                              eq<EofMode::Neg1> >>
                                  [&] { tape[dp] = 255; },
                              eq<EofMode::Nop> >> [] {});
                    }
                  },
              eq<Op::PutChar> >>
                  [&] {
                    output.push_back(static_cast<char>(ins.a));
                  },
              eq<Op::Jz> >>
                  [&] {
                    if (tape[dp] == 0)
                      ip = static_cast<std::size_t>(ins.a);
                  },
              eq<Op::Jnz> >>
                  [&] {
                    if (tape[dp] != 0)
                      ip = static_cast<std::size_t>(ins.a);
                  });
    }
    return output;
  }

  inline ParseResult compile_ast(std::string_view src,
                                 int              opt_level = 2) {
    return ptn::match<ParseResult>(parse(tokenize(src)))
           | on(
               $(is<Block>) >>
                   [&](Block prog) {
                     if (opt_level <= 0)
                       return prog;
                     Block opt = optimize(prog, true);
                     if (opt_level >= 2) {
                       opt = partial_eval(opt);
                       strip_trailing_dead(opt);
                     }
                     return opt;
                   },
               $(is<CompileError>) >> _);
  }

} // namespace bf::ptn_impl
