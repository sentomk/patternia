#pragma once

// Shared types for the Brainfuck compiler implementations
// (bf_std.hpp / bf_ptn.hpp).

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace bf {

  enum class EofMode : std::uint8_t {
    Zero,
    Neg1,
    Nop
  };
  enum class Command : std::uint8_t {
    Run,
    EmitC,
    DumpIr,
    Lint
  };

  struct SourceLoc {
    std::size_t line;
    std::size_t col;
  };

  struct CompileError {
    SourceLoc   loc;
    std::string message;
  };

  enum class WarningKind : std::uint8_t {
    DeadLeadingLoop,
    DeadAfterZero,
    InfiniteEmptyLoop,
    ConstantInfiniteLoop,
    SelfCancellingOps,
  };

  struct Warning {
    WarningKind kind;
    std::size_t op_index;
  };

  // --- Tokens ---

  enum class Token : std::uint8_t {
    Inc,       // +
    Dec,       // -
    Right,     // >
    Left,      // <
    Out,       // .
    In,        // ,
    LoopOpen,  // [
    LoopClose, // ]
  };

  struct LocatedToken {
    Token     kind;
    SourceLoc loc;
  };

  // --- IR (11 node kinds) ---

  struct Add {
    int delta;
  };
  struct Set {
    std::uint8_t value;
  };
  struct Move {
    int offset;
  };
  struct AddAt {
    int offset;
    int delta;
  };
  struct Clear {};
  struct Scan {
    int step;
  };
  struct MulTerm {
    int offset;
    int factor;
  };
  struct MulAdd {
    std::vector<MulTerm> terms;
  };
  struct Out {};
  struct In {};
  struct PrintStr {
    std::string text;
  };
  struct Block;
  struct Loop {
    std::unique_ptr<Block> body;
  };

  using Node = std::variant<Add,
                            Set,
                            Move,
                            AddAt,
                            Clear,
                            Scan,
                            MulAdd,
                            Out,
                            In,
                            PrintStr,
                            Loop>;

  struct Block {
    std::vector<Node> ops;
  };

  using ParseResult = std::variant<Block, CompileError>;

  // --- Bytecode ---

  enum class Op : std::uint8_t {
    Add,
    Set,
    Move,
    AddAt,
    Clear,
    Scan,
    MulAdd,
    Out,
    In,
    PutChar,
    Jz,
    Jnz,
  };

  struct Instr {
    std::uint8_t op;
    int          a;
    int          b;
  };

  constexpr Instr make_instr(Op op, int a = 0, int b = 0) {
    return {static_cast<std::uint8_t>(op), a, b};
  }

  // Multiplicative inverse of an odd integer modulo 256 (Newton's
  // method).
  constexpr int mod256_inv(int a) {
    unsigned x = static_cast<unsigned>(a) & 0xffu;
    x *= 2u - static_cast<unsigned>(a) * x;
    x *= 2u - static_cast<unsigned>(a) * x;
    x *= 2u - static_cast<unsigned>(a) * x;
    return static_cast<int>(x & 0xffu);
  }

  inline std::string escape_c_string(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 4);
    for (unsigned char c : s) {
      if (c == '\n')
        out += "\\n";
      else if (c == '\r')
        out += "\\r";
      else if (c == '\t')
        out += "\\t";
      else if (c == '\\')
        out += "\\\\";
      else if (c == '"')
        out += "\\\"";
      else if (c >= 32 && c < 127)
        out.push_back(static_cast<char>(c));
      else {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "\\x%02x", c);
        out += buf;
      }
    }
    return out;
  }

  inline std::optional<std::string>
  read_file_text(const std::string &path) {
    std::ifstream ifs(path, std::ios::binary);
    if (!ifs)
      return std::nullopt;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
  }

} // namespace bf
