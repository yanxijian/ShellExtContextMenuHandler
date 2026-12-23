# Changelog

All notable changes to this project are documented here. Change log entries
follow the spirit of Keep a Changelog; versions use the DLL/`project(... VERSION)`
number.

## [Unreleased]

### Changed

- README is maintained in four languages: `README.md` (English default), `README.zh-CN.md`, `README.ja.md` and `README.ko.md`. The language switch line is validated by RepoRules `markdown.languages`, which replaced the old `bilingual_pairs` check.
- Repository rules now come from [RepoRules](https://github.com/yanxijian/RepoRules)
  instead of the repo-local scripts/check_repo_rules.py: the checker is vendored
  as scripts/repo_rules.py, the policy lives in repo-rules.json, and
  hygiene.yml additionally fails when the vendored copy falls behind upstream.
  Rule set is unchanged (encoding/BOM/EOL, 140 columns, no #pragma comment(lib),
  include guards, version sync, changelog, links, bilingual pairs, required files);
  the local checker and its unit tests are removed.
- `menu.json` caching now keys on path, size and last-write time, so editing the
  file is picked up on the next context menu without restarting Explorer.
  Replacing a DLL that Explorer already loaded still requires an Explorer restart;
  the README and architecture docs now state this.
- Registration docs now describe partial-failure cleanup accurately: a failed
  `DllRegisterServer` removes every configured target and the CLSID entry instead
  of restoring the pre-install state.
- Removed unused code: `MenuActionHandler`, the non-document `LoadMenuConfig`
  overload, unused `OsVersion` predicates and the default-chain
  `ExecutorRegistry::ExecuteChain` overload.
- CI whitespace check now diffs the pushed or pull-request range instead of an
  empty working-tree diff.
- Registry helpers now take an explicit root key and the registration
  transaction lives in `RegisterShellExtension`/`UnregisterShellExtension`, so
  the same code runs against `HKEY_CLASSES_ROOT` in production and a disposable
  `HKCU` subtree in tests.
- `LaunchExecutor` now rejects relative executable paths (quoted or unquoted)
  so the executable never resolves against Explorer's current directory.
- `README` test coverage text, launch-resolution rules, and the security policy
  now document the expanded test suite, relative-path rejection and the
  administrator-only configuration directory trust boundary.
- CI no longer rebuilds when only `scripts/**` changes, and Dependabot watches
  the pinned GitHub Actions.
- Icon loading is cached by icon spec, DPI, module and source-file stamp; callers
  receive owned bitmap copies and the cache is bounded and thread-safe.
- Added `tools/package_release.ps1` and `.github/workflows/release.yml`: pushing
  a `v*` tag builds x64/x86 Release, runs CTest, produces ZIPs with SHA256
  checksums and creates a GitHub Release; manual dispatch only packages.
- Formatted all first-party C/C++ files with clang-format 20.1.8 and added
  `scripts/format_source.py` (`--check`/`--fix`); hygiene CI and the pre-commit
  hook now enforce `.clang-format`.

### Fixed

- `InvokeCommand` now accepts a null verb as command offset 0
  (`MAKEINTRESOURCE(0)` is a null pointer), so the first menu item can be invoked
  by offset.
- `CreateBitmapFromRgba` deletes the DIB section when `CreateDIBSection` returns a
  null bits pointer.
- `JsonFilterGate` now evaluates the empty-selection rule before the
  `foldersOnly` check that requires selected folders, so `directoryBackground`
  items such as `Demo -DB` are no longer rejected.
- Removed stale `scripts/tests` instructions from the READMEs, architecture and
  contributing docs; the repo-local checker tests were removed when RepoRules was
  adopted.
- Fixed an escaped backslash in this changelog that corrupted the
  `repo-rules.json` sentence.
- `QuotePath` now applies `CommandLineToArgvW` backslash and quote escaping, so
  paths with spaces ending in a backslash keep their argument boundary.
- `demo:hideTemp` now also matches a selected folder whose name is `temp` and
  normalizes forward slashes in the path.
- `RegisterInprocServer` removes a newly created partial CLSID key when a later
  value write fails, without deleting a pre-existing registration.
- `MenuConfig` UTF-8 conversion now uses `MB_ERR_INVALID_CHARS`, matching the
  registration config parser.

### Added

- CTest coverage for gate chain semantics and `JsonFilterGate`, `InvokeCommand`
  and `QueryContextMenu` behavior, config cache invalidation, register
  transaction rollback and idempotent cleanup, executor chain ordering,
  `demo:hideTemp`/`demo:readOnlyDisable`, path helper edge cases and icon
  provider cache ownership.

## [1.0.0] - 2026-10-18

### Added

- Configurable Explorer context-menu extension with file, directory, background,
  drive and filesystem-object targets.
- Strict JSON validation for menu and registration configuration.
- Gate/executor chains, SVG/BMP icons and DPI-aware menu bitmaps.
- COM exception firewalls, ANSI/Unicode verb handling, long-path support and
  transactional registration with `SHChangeNotify`.
- Static CRT linking, version resource, installation scripts and license notices.
- CTest suite and CI matrix for x64 Release/Debug and x86 Release.
- Repository rules checker, pre-commit hook and hygiene CI.
- Changelog and project-local agent instructions.
- Contributing, security and issue/PR templates.

### Changed

- Standardized C/C++ source encoding/line endings and removed `#pragma comment(lib)`.
- Documented the repository's build, validation, release and contribution rules.

[Unreleased]: https://github.com/yanxijian/ShellExtContextMenuHandler/compare/v1.0.0...HEAD
[1.0.0]: https://github.com/yanxijian/ShellExtContextMenuHandler/releases/tag/v1.0.0
