// CLI and self-test runner for the Patternia Brainfuck compiler.
//
// Usage:
//   example_brainfuck [test [dir]]
//   example_brainfuck <run|emit|dump-ir|lint> [-O0|-O1|-O2]
//                     [--eof zero|neg1|nop] (-f <file> | <code>)
//                     [input]

#include "bf_ptn.hpp"

#include <cstdio>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

using namespace bf;
namespace impl = bf::ptn_impl;

#ifndef PTN_BF_DEFAULT_TEST_DIR
#define PTN_BF_DEFAULT_TEST_DIR "tests"
#endif

namespace {

  std::string load_test_bf(const std::string &dir,
                           const std::string &name) {
    auto text = read_file_text(dir + "/" + name);
    if (!text) {
      std::fprintf(stderr,
                   "missing test file: %s/%s\n",
                   dir.c_str(),
                   name.c_str());
      return {};
    }
    return *text;
  }

  int run_tests(const std::string &test_dir) {
    // 1. tests/hello.bf: -O0 vs -O1 vs -O2 (partial_eval collapses
    // to 1 PrintStr)
    std::string hello = load_test_bf(test_dir, "hello.bf");
    if (hello.empty()) {
      return 1;
    }
    auto r0 = impl::compile_ast(hello, 0);
    auto r1 = impl::compile_ast(hello, 1);
    auto r2 = impl::compile_ast(hello, 2);
    if (!std::holds_alternative<Block>(r0)
        || !std::holds_alternative<Block>(r1)
        || !std::holds_alternative<Block>(r2)) {
      return 1;
    }
    const auto &b2 = std::get<Block>(r2);
    if (b2.ops.size() != 1
        || !std::holds_alternative<PrintStr>(b2.ops[0])) {
      return 1;
    }
    auto        bc0  = impl::compile_bc(std::get<Block>(r0));
    auto        bc1  = impl::compile_bc(std::get<Block>(r1));
    auto        bc2  = impl::compile_bc(b2);
    std::string out0 = impl::run_bc(bc0);
    std::string out1 = impl::run_bc(bc1);
    std::string out2 = impl::run_bc(bc2);
    if (out0 != "Hello World!\n" || out1 != out0 || out2 != out0) {
      return 1;
    }
    std::printf("[test 1] hello.bf    : %zu (-O0) -> %zu (-O1) -> "
                "%zu (-O2, 1 "
                "PrintStr), output: %s",
                bc0.size(),
                bc1.size(),
                bc2.size(),
                out2.c_str());

    // 2. tests/echo.bf
    std::string echo = load_test_bf(test_dir, "echo.bf");
    auto        re   = impl::compile_ast(echo, 2);
    if (!std::holds_alternative<Block>(re)) {
      return 2;
    }
    std::string out_echo = impl::run_bc(
        impl::compile_bc(std::get<Block>(re)), "patternia 1.0");
    if (out_echo != "patternia 1.0") {
      return 2;
    }
    std::printf("[test 2] echo.bf     : %s\n", out_echo.c_str());

    // 3. tests/add.bf: single-digit adder ("3" + "5" = "8")
    std::string add = load_test_bf(test_dir, "add.bf");
    auto        ra  = impl::compile_ast(add, 2);
    if (!std::holds_alternative<Block>(ra)) {
      return 3;
    }
    std::string out_add = impl::run_bc(
        impl::compile_bc(std::get<Block>(ra)), "35");
    if (out_add != "8") {
      return 3;
    }
    std::printf("[test 3] add.bf      : 3 + 5 = %s\n",
                out_add.c_str());

    // 4. tests/peephole.bf (-O1): dead loops, Set, MulAdd, AddAt,
    // Scan
    std::string peep = load_test_bf(test_dir, "peephole.bf");
    auto        rp   = impl::compile_ast(peep, 1);
    auto       *pp   = std::get_if<Block>(&rp);
    if (!pp || pp->ops.size() != 5
        || !std::holds_alternative<In>(pp->ops[0])
        || !std::holds_alternative<Set>(pp->ops[1])
        || !std::holds_alternative<MulAdd>(pp->ops[2])
        || !std::holds_alternative<AddAt>(pp->ops[3])
        || !std::holds_alternative<Scan>(pp->ops[4])) {
      return 4;
    }
    std::printf("[test 4] peephole.bf : 5 ops (In, Set{%u}, MulAdd, "
                "AddAt{+%d,+%d}, Scan{+%d})\n",
                std::get<Set>(pp->ops[1]).value,
                std::get<AddAt>(pp->ops[3]).offset,
                std::get<AddAt>(pp->ops[3]).delta,
                std::get<Scan>(pp->ops[4]).step);

    // 5. tests/eof.bf (-O2): flush state before In, then zero / neg1
    // / nop
    std::string eof_src = load_test_bf(test_dir, "eof.bf");
    auto        rf      = impl::compile_ast(eof_src, 2);
    if (!std::holds_alternative<Block>(rf)) {
      return 5;
    }
    auto bc_eof = impl::compile_bc(std::get<Block>(rf));
    auto z      = static_cast<unsigned char>(
        impl::run_bc(bc_eof, "", EofMode::Zero)[0]);
    auto n = static_cast<unsigned char>(
        impl::run_bc(bc_eof, "", EofMode::Neg1)[0]);
    auto k = static_cast<unsigned char>(
        impl::run_bc(bc_eof, "", EofMode::Nop)[0]);
    if (z != 0 || n != 255 || k != 2) {
      return 5;
    }
    std::printf(
        "[test 5] eof.bf      : zero=%u neg1=%u nop=%u\n", z, n, k);

    // 6. tests/odd_mul.bf: generalized odd-step MulAdd ('A' -> '=')
    std::string odd = load_test_bf(test_dir, "odd_mul.bf");
    auto        ro0 = impl::compile_ast(odd, 0);
    auto        ro2 = impl::compile_ast(odd, 2);
    if (!std::holds_alternative<Block>(ro0)
        || !std::holds_alternative<Block>(ro2)) {
      return 6;
    }
    std::string out_o0 = impl::run_bc(
        impl::compile_bc(std::get<Block>(ro0)), "A");
    std::string out_o2 = impl::run_bc(
        impl::compile_bc(std::get<Block>(ro2)), "A");
    if (out_o0 != "=" || out_o2 != "=") {
      return 6;
    }
    std::printf(
        "[test 6] odd_mul.bf  : 'A' -> '%s' (MulAdd generalized)\n",
        out_o2.c_str());

    // 7. tests/lint.bf: static linter catches all 5 warning kinds
    std::string lint_src = load_test_bf(test_dir, "lint.bf");
    auto        rl       = impl::compile_ast(lint_src, 0);
    if (!std::holds_alternative<Block>(rl)) {
      return 7;
    }
    auto     warnings = impl::analyze_warnings(std::get<Block>(rl));
    unsigned mask     = 0;
    for (const auto &w : warnings) {
      mask |= 1u << static_cast<unsigned>(w.kind);
    }
    if (mask != 0x1fu) {
      return 7;
    }
    std::printf("[test 7] lint.bf     : %zu warnings (all 5 kinds "
                "detected)\n",
                warnings.size());

    // 8. tests/err_unclosed.bf & tests/err_unmatched.bf
    auto e1 = impl::compile_ast(
        load_test_bf(test_dir, "err_unclosed.bf"), 2);
    auto e2 = impl::compile_ast(
        load_test_bf(test_dir, "err_unmatched.bf"), 2);
    if (!std::holds_alternative<CompileError>(e1)
        || !std::holds_alternative<CompileError>(e2)) {
      return 8;
    }
    const auto &err1 = std::get<CompileError>(e1);
    const auto &err2 = std::get<CompileError>(e2);
    std::printf(
        "[test 8] errors      : %zu:%zu (%s), %zu:%zu (%s)\n",
        err1.loc.line,
        err1.loc.col,
        err1.message.c_str(),
        err2.loc.line,
        err2.loc.col,
        err2.message.c_str());

    // 9. Optimized IR dump (-O2) for hello.bf
    std::printf("[test 9] hello -O2 IR: %s",
                impl::dump_ir(b2).c_str());
    return 0;
  }

} // namespace

int main(int argc, char **argv) {
  if (argc <= 1) {
    return run_tests(PTN_BF_DEFAULT_TEST_DIR);
  }

  std::string_view cmd_arg = argv[1];
  if (cmd_arg == "test") {
    return run_tests(argc >= 3 ? argv[2] : PTN_BF_DEFAULT_TEST_DIR);
  }

  std::optional<Command> cmd;
  if (cmd_arg == "run") {
    cmd = Command::Run;
  }
  else if (cmd_arg == "emit") {
    cmd = Command::EmitC;
  }
  else if (cmd_arg == "dump-ir") {
    cmd = Command::DumpIr;
  }
  else if (cmd_arg == "lint") {
    cmd = Command::Lint;
  }

  if (!cmd) {
    std::fprintf(
        stderr,
        "usage: %s [test [dir] | <run|emit|dump-ir|lint> "
        "[-O0|-O1|-O2] [--eof zero|neg1|nop] (-f <file> | <code>) "
        "[input]]\n",
        argv[0]);
    return 1;
  }

  int     opt_level = (*cmd == Command::Lint) ? 0 : 2;
  EofMode eof       = EofMode::Zero;
  std::optional<std::string> source;
  std::string_view           input;

  for (int i = 2; i < argc; ++i) {
    std::string_view arg = argv[i];
    if (arg == "-O0") {
      opt_level = 0;
    }
    else if (arg == "-O1") {
      opt_level = 1;
    }
    else if (arg == "-O2") {
      opt_level = 2;
    }
    else if (arg == "--eof" && i + 1 < argc) {
      std::string_view m = argv[++i];
      if (m == "zero") {
        eof = EofMode::Zero;
      }
      else if (m == "neg1") {
        eof = EofMode::Neg1;
      }
      else if (m == "nop") {
        eof = EofMode::Nop;
      }
      else {
        std::fprintf(stderr, "unknown eof mode: %s\n", argv[i]);
        return 1;
      }
    }
    else if (arg == "-f" && i + 1 < argc) {
      source = read_file_text(argv[++i]);
      if (!source) {
        std::fprintf(stderr, "cannot read file: %s\n", argv[i]);
        return 1;
      }
    }
    else if (!source) {
      source = std::string(arg);
    }
    else {
      input = arg;
    }
  }

  if (!source) {
    std::fprintf(stderr, "missing brainfuck source\n");
    return 1;
  }

  ParseResult res = impl::compile_ast(*source, opt_level);
  if (const auto *e = std::get_if<CompileError>(&res)) {
    std::fprintf(stderr,
                 "compile error at %zu:%zu: %s\n",
                 e->loc.line,
                 e->loc.col,
                 e->message.c_str());
    return 1;
  }

  const auto &prog = std::get<Block>(res);
  switch (*cmd) {
  case Command::Lint: {
    for (const auto &w : impl::analyze_warnings(prog)) {
      std::printf("warning [op %zu]: %s\n",
                  w.op_index,
                  impl::format_warning(w.kind));
    }
    return 0;
  }
  case Command::DumpIr:
    std::fputs(impl::dump_ir(prog).c_str(), stdout);
    return 0;
  case Command::EmitC:
    std::fputs(impl::emit_c(prog, eof).c_str(), stdout);
    return 0;
  case Command::Run: {
    std::string out = impl::run_bc(
        impl::compile_bc(prog), input, eof);
    std::fwrite(out.data(), 1, out.size(), stdout);
    return 0;
  }
  }
  return 1;
}
