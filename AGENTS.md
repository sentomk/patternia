# Agent Guide

This file guides coding agents both when **helping users use Patternia** and
when **contributing to this repository**.

## Using Patternia (User-Facing Skills)

If a user shares this repository (e.g. "How do I use
`https://github.com/patternia/patternia`?") or asks you to integrate, write,
migrate, or optimize Patternia code, load the matching skill under
`ai/skills/<name>/SKILL.md` first:

| Skill | Use when |
|---|---|
| [`using-patternia`](ai/skills/using-patternia/SKILL.md) | Answering how to use Patternia, installing it, or writing general C++17+ Patternia v1.0 code (start here) |
| [`patternia-patterns`](ai/skills/patternia-patterns/SKILL.md) | Writing nested, exhaustive, domain-checked (`on<E>`, `on<ptn::within<L, H>>`), or move-only owned matches |
| [`patternia-migration`](ai/skills/patternia-migration/SKILL.md) | Upgrading Patternia 0.9.x code to v1.0 or troubleshooting Patternia compiler diagnostics |
| [`patternia-performance`](ai/skills/patternia-performance/SKILL.md) | Keeping matches on keyed `switch` dispatch, caching case packs, avoiding copies, or checking generated assembly |

Key documentation and examples for users:

- Quick start & cookbook: [`docs/guide/getting-started.md`](docs/guide/getting-started.md), [`docs/guide/patterns-cookbook.md`](docs/guide/patterns-cookbook.md)
- API reference: [`docs/api.md`](docs/api.md)
- End-to-end example: [`examples/brainfuck/`](examples/brainfuck/) (multi-pass Brainfuck compiler in Patternia 1.0)

---

## Contributing to This Repository

Humans should start with [CONTRIBUTING.md](CONTRIBUTING.md), which holds the
full rules.

### Build and test

```bash
cmake -S . -B build -DPTN_BUILD_TESTS=ON -DPTN_BUILD_EXAMPLES=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Patternia is a header-only C++17 library under `include/ptn/`. Logic changes
need tests under `tests/`. After changing `include/` or the version, run
`python3 scripts/amalgamate.py` and commit the regenerated
`single_include/ptn/patternia.hpp` (CI checks it with `--check`). Formatting
is checked in CI with the `clang-format` version pinned in
`tools/requirements.txt`.

### Changes and pull requests

- `main` is protected. Never push to it; open a pull request from a branch
  (`feat/`, `fix/`, `docs/`, `test/`, `chore/`, or `release/X.Y.Z` for a
  release).
- One commit per pull request. Commit subjects and PR titles use Conventional
  Commits (`scripts/check_commit_msg.py` checks them); body prose wraps at 72
  characters.
- PR bodies need the bold sections `**Summary**`, `**Changes**`, and
  `**Testing**`.
- Version numbers follow the Versioning section of
  [CONTRIBUTING.md](CONTRIBUTING.md#versioning). From v1.0.0 on, removed or
  renamed API and behavior changes bump the major, new API bumps the minor,
  and patch releases hold fixes only.
- Do not add attribution trailers or "generated with" lines to commits, pull
  requests, release notes, or downstream pull requests.
