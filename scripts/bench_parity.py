#!/usr/bin/env python3
"""Compare each Patternia API shape with the same code written by hand.

bench/parity_kernels.hpp holds one pair of kernels per scenario,
ptn_<name> and hand_<name>. This script reports, per compiler:

  code   compiles the header alone and reads each kernel's code
         (x86-64 or AArch64, with objdump or llvm-objdump):
         instructions, calls (and calls into Patternia), stack
         stores and indirect jumps (jump tables).
  time   runs ptn_bench_parity and gives the time of each Patternia
         kernel as a ratio to its hand-written pair.

Usage:
  scripts/bench_parity.py code --compiler g++-12 --compiler clang++-19
  scripts/bench_parity.py time --bench build/bench/ptn_bench_parity
"""

import argparse
import json
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
HEADER = ROOT / "bench" / "parity_kernels.hpp"


def scenarios():
    """(name, ptn kernel, hand kernel) from PTN_PARITY_SCENARIOS."""
    text = HEADER.read_text()
    block = text[text.index("#define PTN_PARITY_SCENARIOS"):]
    return re.findall(r"X\((\w+), (\w+), (\w+)\)", block)


def kernel_code(compiler, opt, std, objdump):
    """Map each kernel name to its instruction lines."""
    with tempfile.TemporaryDirectory() as tmp:
        source = pathlib.Path(tmp) / "kernels.cpp"
        source.write_text(f'#include "{HEADER}"\n')
        obj = pathlib.Path(tmp) / "kernels.o"
        subprocess.run(
            [compiler, f"-std={std}", opt, f"-I{ROOT / 'include'}",
             "-c", str(source), "-o", str(obj)],
            check=True)
        dump = subprocess.run(
            [objdump, "-dr", "-C", "--no-show-raw-insn", str(obj)],
            check=True, capture_output=True, text=True).stdout
    code, name = {}, None
    for line in dump.splitlines():
        head = re.match(r"^[0-9a-f]+ <([^>]+)>:", line)
        if head:
            # Mach-O prefixes C names with `_`. GCC splits code it
            # expects never to run off as name.cold: it is reported
            # apart, since it does not run in the hot loop.
            name = re.sub(r"\.cold(\.\d+)?$", ".cold", head.group(1))
            name = re.sub(r"^_(?=(ptn|hand)_)", "", name)
            code.setdefault(name, [])
        elif name is not None and line.strip():
            code[name].append(line)
    return code


def metrics(lines):
    # With -r, objdump prints relocations as their own lines, with an
    # offset like an instruction: they are not instructions.
    reloc_lines = [l for l in lines if re.search(r"\bR_|RELOC", l)]
    instructions = [l for l in lines
                    if re.match(r"^\s+[0-9a-f]+:", l)
                    and l not in reloc_lines]
    relocs = [l for l in reloc_lines
              if re.search(r"R_X86_64_(PLT32|PC32)|R_AARCH64_CALL26"
                           r"|ARM64_RELOC_BRANCH26", l)]
    # x86-64: call, stores through %rsp/%rbp, jmp *reg.
    # AArch64: bl, str/stp to [sp]/[x29], br reg.
    calls = [l for l in instructions
             if re.search(r"\bcall|\tbl\t|\sbl\s", l)]
    ptn_calls = [l for l in relocs if "ptn::" in l]
    stores = [l for l in instructions
              if re.search(r"\bmov\w*\s+[^,]+,-?(0x[0-9a-f]+)?\(%r[sb]p\)",
                           l)
              or re.search(r"\bst(r\w*|p)\s.*\[(sp|x29)", l)]
    jumps = [l for l in instructions
             if re.search(r"\bjmp\s+\*|\sbr\s+x", l)]
    return {
        "ins": len(instructions),
        "calls": len(calls),
        "ptn_calls": len(ptn_calls),
        "stores": len(stores),
        "jtab": len(jumps),
    }


def report_code(args):
    for compiler in args.compiler:
        for opt in args.opt:
            code = kernel_code(compiler, opt, args.std, args.objdump)
            print(f"\n### {compiler} {opt} {args.std}\n")
            print("| scenario | ins ptn/hand | calls ptn/hand "
                  "(into ptn) | stack stores ptn/hand | "
                  "jump tables ptn/hand | cold ins ptn/hand |")
            print("|---|---|---|---|---|---|")
            for name, ptn, hand in scenarios():
                p = metrics(code.get(ptn, []))
                h = metrics(code.get(hand, []))
                pc = metrics(code.get(ptn + ".cold", []))["ins"]
                hc = metrics(code.get(hand + ".cold", []))["ins"]
                ratio = p["ins"] / h["ins"] if h["ins"] else float("nan")
                print(f"| {name} | {p['ins']}/{h['ins']} ({ratio:.2f}x) "
                      f"| {p['calls']}/{h['calls']} ({p['ptn_calls']}) "
                      f"| {p['stores']}/{h['stores']} "
                      f"| {p['jtab']}/{h['jtab']} | {pc}/{hc} |")


def report_time(args):
    out = subprocess.run(
        [args.bench, "--benchmark_format=json",
         f"--benchmark_repetitions={args.repetitions}",
         "--benchmark_report_aggregates_only=true",
         f"--benchmark_min_time={args.min_time}s"],
        check=True, capture_output=True, text=True).stdout
    data = json.loads(out)
    median = {}
    for b in data["benchmarks"]:
        if b.get("aggregate_name") == "median":
            median[b["run_name"]] = b["real_time"]
    unit = data["benchmarks"][0].get("time_unit", "ns")
    print(f"\n### {pathlib.Path(args.bench).name} "
          f"(median of {args.repetitions})\n")
    print(f"| scenario | ptn ({unit}) | hand ({unit}) | ptn / hand |")
    print("|---|---|---|---|")
    for name, _, _ in scenarios():
        p = median.get(f"parity/{name}/ptn")
        h = median.get(f"parity/{name}/hand")
        if p is None or h is None:
            continue
        print(f"| {name} | {p:,.0f} | {h:,.0f} | {p / h:.2f}x |")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="mode", required=True)
    code = sub.add_parser("code")
    code.add_argument("--compiler", action="append", required=True)
    code.add_argument("--opt", action="append")
    code.add_argument("--std", default="c++17")
    code.add_argument("--objdump", default="objdump",
                      help="objdump or llvm-objdump (macOS)")
    time = sub.add_parser("time")
    time.add_argument("--bench", required=True)
    time.add_argument("--repetitions", type=int, default=5)
    time.add_argument("--min-time", type=float, default=0.2)
    args = parser.parse_args()
    if args.mode == "code":
        args.opt = args.opt or ["-O2"]
        report_code(args)
    else:
        report_time(args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
