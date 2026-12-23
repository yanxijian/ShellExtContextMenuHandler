# Agent instructions

This file is the project-local source of truth for agents working on
`ShellExtContextMenuHandler`. The workspace root `AGENTS.md` still applies; this
file only narrows it for this repository.

Rules marked **[CI]** are enforced by `scripts/repo_rules.py` (RepoRules, configured by `repo-rules.json`) and/or the
hygiene workflow. Rules marked **[review]** need judgement.

## Repository

A Windows Explorer `IContextMenu` shell extension built as a COM in-proc DLL.

- `config/` - menu and registration JSON, plus icons.
- `src/extension/` - COM entry point, class factory, handler object, exception guard.
- `src/context/` - selection context and shell target classification.
- `src/gates/`, `src/actions/`, `src/icons/`, `src/menu/` - extension points.
- `src/registry/` - registry lifecycle and registration config.
- `tests/` - CTest suite; `tools/` - scripts and config validation.

## Build and test

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DSHELLEXT_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python tools/validate_menu_json.py
```

Run the repository rules before pushing:

```powershell
python scripts/repo_rules.py check --config repo-rules.json
python scripts/repo_rules.py fix --config repo-rules.json   # only when it reports BOM/EOL
python scripts/format_source.py --check                     # C/C++ formatting (clang-format 20.1.8)
```

Install the optional pre-commit hook once per clone:

```powershell
git config core.hooksPath .githooks
```

## Hard rules

### R1 - C/C++ is UTF-8 BOM + CRLF **[CI]**

Every hand-written `.h/.hpp/.c/.cc/.cpp` file is UTF-8 with BOM and CRLF.
`src/resources/resource.h` is UTF-16LE and is excluded. Use
`python scripts/repo_rules.py fix --config repo-rules.json` to repair BOM/line endings.

### R2 - 140 columns, `.clang-format` is authoritative **[CI]**

`ColumnLimit: 140`, tabs for indentation, CRLF. The checker enforces the width
limit; CI also runs `python scripts/format_source.py --check` with clang-format
20.1.8. Do not mix unrelated reformatting into a focused change.

### R3 - Windows libraries through CMake **[CI]**

Do not use `#pragma comment(lib, ...)` or `#pragma comment(linker, ...)`. Add the
library to `target_link_libraries` so CMake, Ninja and non-MSVC toolchains see it.

### R4 - Headers are self-contained **[CI]**

`#pragma once` is the first significant line. Do not put `using namespace` at
namespace scope. Keep includes needed by only one `.cpp` in that `.cpp`.

### R5 - One version **[CI]**

`project(... VERSION x.y.z)` in `CMakeLists.txt`,
`SHELLEXT_VERSION_*` in `include/shell_ext/common.h`, and `FILEVERSION` in
`src/resources/Version.rc` must agree.

### R6 - Changelog **[CI]**

Keep a `## [Unreleased]` section in `CHANGELOG.md`. Every `## [x]` heading needs
a matching `[x]: <url>` definition. Record behavior changes and new knobs there.

### R7 - Line endings follow `.gitattributes` **[CI]**

| Path | Repository and checkout |
|---|---|
| `*.c *.cc *.cpp *.cxx *.h *.hh *.hpp *.hxx` | UTF-8 BOM + CRLF, `-text` |
| `*.md` | CRLF |
| `*.bat *.cmd` | CRLF |
| CMake, scripts, JSON, YAML, `.def`, `.in` | LF |
| `src/resources/resource.h`, main `.rc` | UTF-16LE, `-text` |

### R8 - Documentation links resolve **[CI]**

Relative Markdown links must resolve. The four READMEs (`README.md`, `README.zh-CN.md`,
`README.ja.md`, `README.ko.md`) must each link to the other three in the configured order,
and the architecture, contributing and security documents must keep their language pairs.

### R9 - Prose is English **[CI]**

Code comments and commit messages are written in **English**. A quotation, a data
sample or a pointer to a Chinese document heading may stay in its original
language, marked with `cjk-ok` on that line (a comment) or anywhere in the
message (a commit).

- `comments.english` flags non-Latin script in comments; `commit_message.english`
  rejects a non-English commit in the `.githooks/commit-msg` hook.
- The translated documents (`README.zh-CN.md` and the `docs/*.en.md` pairs) are
  the exception: they *are* the other language, and `markdown.translations`
  tracks them by hash.

## Review and change discipline

- Correctness first, then lifetime/resource ownership, threading, compatibility,
  maintainability, style. List deliberate non-changes.
- Keep a change focused. Do not mass-format or rename unrelated code.
- A behavior/config change updates tests, `tools/validate_menu_json.py` when
  applicable, README/architecture docs and `CHANGELOG.md`.
- New registry/COM paths need partial-failure rollback, idempotency and legacy
  cleanup; never delete a shared parent key.
- Before commit: build, ctest, menu validation, repository rules and
  `git diff --check` (with `core.whitespace=cr-at-eol` for CRLF files).
