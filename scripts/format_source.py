#!/usr/bin/env python3
"""Check or apply .clang-format to first-party C/C++ sources."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE_EXTENSIONS = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx"}
EXCLUDED_PREFIXES = ("third_party/",)
EXCLUDED_FILES = {"src/resources/resource.h"}


def find_clang_format() -> str | None:
    override = os.environ.get("CLANG_FORMAT")
    if override:
        resolved = shutil.which(override)
        if resolved:
            return resolved
        print(f"format_source: CLANG_FORMAT not found: {override}", file=sys.stderr)
        return None

    executable_name = "clang-format.exe" if os.name == "nt" else "clang-format"
    sibling = Path(sys.executable).resolve().parent / executable_name
    if sibling.is_file():
        return str(sibling)

    return shutil.which("clang-format")


def list_sources() -> list[str]:
    result = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-z"], capture_output=True, check=True)
    sources: list[str] = []
    for raw in result.stdout.split(b"\0"):
        if not raw:
            continue
        relative = raw.decode("utf-8")
        if relative in EXCLUDED_FILES or relative.startswith(EXCLUDED_PREFIXES):
            continue
        if Path(relative).suffix.lower() in SOURCE_EXTENSIONS:
            sources.append(relative)
    return sorted(sources)


def format_content(clang_format: str, relative: str, content: bytes) -> bytes:
    result = subprocess.run(
        [clang_format, "--style=file", f"--assume-filename={ROOT / relative}"],
        input=content,
        capture_output=True,
        check=False,
    )
    if result.returncode != 0:
        message = result.stderr.decode("utf-8", errors="replace").strip()
        raise RuntimeError(f"clang-format failed for {relative}: {message}")
    return result.stdout


def main() -> int:
    parser = argparse.ArgumentParser(description="Check or apply .clang-format to first-party C/C++ sources.")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--check", action="store_true", help="report files that need formatting (default)")
    mode.add_argument("--fix", action="store_true", help="rewrite files in place")
    args = parser.parse_args()

    clang_format = find_clang_format()
    if clang_format is None:
        print("format_source: clang-format not found in PATH", file=sys.stderr)
        return 1

    sources = list_sources()
    changed: list[str] = []
    for relative in sources:
        path = ROOT / relative
        original = path.read_bytes()
        formatted = format_content(clang_format, relative, original)
        if formatted == original:
            continue
        changed.append(relative)
        if args.fix:
            path.write_bytes(formatted)

    if args.fix:
        print(f"format_source: formatted {len(changed)} of {len(sources)} file(s)")
        return 0

    if changed:
        print("format_source: files need formatting (run `python scripts/format_source.py --fix`):", file=sys.stderr)
        for relative in changed:
            print(f"  {relative}", file=sys.stderr)
        return 1

    print(f"format_source: clean ({len(sources)} file(s))")
    return 0


if __name__ == "__main__":
    sys.exit(main())
