#!/usr/bin/env python3

import argparse
from pathlib import Path
import re
import subprocess
import sys
from typing import Iterable, TextIO

REPO_DIR = Path(__file__).resolve().parent.parent
HEADER_DIR = REPO_DIR / "include"
SOURCE_DIR = REPO_DIR / "src"
PUBLIC_HEADER = HEADER_DIR / "aparse" / "aparse.h"
LICENSE_FILE = REPO_DIR / "LICENSE"
IMPLEMENTATION_MACRO = "APARSE_IMPLEMENTATION"
BANNER_WIDTH = 75

INCLUDE_RE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]')
GUARD_RE = re.compile(r"#\s*ifndef\s+([A-Za-z_]\w*)")
DEFINE_RE = re.compile(r"#\s*define\s+([A-Za-z_]\w*)(?:\s+.*)?")


class AmalgamationError(Exception):
    """An input file cannot be represented in the generated header."""


def resolve_project_include(including_path: Path, include_name: str) -> Path | None:
    include_path = Path(include_name)
    candidates = (
        including_path.parent / include_path,
        HEADER_DIR / include_path,
        SOURCE_DIR / include_path,
    )
    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()
    return None


def iter_project_includes(path: Path) -> Iterable[Path]:
    for line_number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        match = INCLUDE_RE.match(line)
        if match is None:
            continue

        include_name = match.group(2)
        included = resolve_project_include(path, include_name)
        if included is not None:
            yield included
        elif match.group(1) == '"':
            raise AmalgamationError(
                f"{path.relative_to(REPO_DIR)}:{line_number}: "
                f"quoted include {include_name!r} could not be found"
            )


def collect_headers(entries: Iterable[Path]) -> list[Path]:
    ordered: list[Path] = []
    visited: set[Path] = set()

    def visit(path: Path) -> None:
        path = path.resolve()
        if path in visited:
            return
        visited.add(path)
        for dependency in iter_project_includes(path):
            if dependency.suffix == ".h":
                visit(dependency)
        ordered.append(path)

    for entry in entries:
        visit(entry)
    return ordered


def outer_guard(lines: list[str]) -> tuple[int, int] | None:
    meaningful = [index for index, line in enumerate(lines) if line.strip()]
    if len(meaningful) < 3:
        return None

    first, second, last = meaningful[0], meaningful[1], meaningful[-1]
    guard_match = GUARD_RE.fullmatch(lines[first].strip())
    define_match = DEFINE_RE.fullmatch(lines[second].strip())
    if guard_match is None or define_match is None:
        return None
    if guard_match.group(1) != define_match.group(1):
        return None
    if not re.match(r"#\s*endif\b", lines[last].strip()):
        return None
    return first, second, last


def strip_file_wrapper(lines: list[str]) -> list[str]:
    result = list(lines)
    first_content = next((i for i, line in enumerate(result) if line.strip()), None)
    if first_content is not None and result[first_content].lstrip().startswith("/*"):
        comment_end = next(
            (i for i in range(first_content, len(result)) if "*/" in result[i]),
            None,
        )
        if comment_end is not None:
            del result[first_content:comment_end + 1]

    guard = outer_guard(result)
    if guard is not None:
        first, second, last = guard
        result[first] = "\n" if result[first].endswith("\n") else ""
        result[second] = "\n" if result[second].endswith("\n") else ""
        result[last] = "\n" if result[last].endswith("\n") else ""
    return result


def emit_file(dest: TextIO, path: Path) -> None:
    lines = strip_file_wrapper(path.read_text(encoding="utf-8").splitlines(keepends=True))
    for line in lines:
        match = INCLUDE_RE.match(line)
        if match is not None and resolve_project_include(path, match.group(2)) is not None:
            continue
        dest.write(line)


def source_commit() -> str:
    try:
        result = subprocess.run(
            ["git", "rev-parse", "HEAD"],
            cwd=REPO_DIR,
            capture_output=True,
            text=True,
            check=True,
        )
    except (OSError, subprocess.CalledProcessError):
        return "unknown"
    return result.stdout.strip()


def write_banner(dest: TextIO, text: str) -> None:
    inner_width = max(BANNER_WIDTH - len("/*  */") - len(text), 0)
    left = inner_width // 2
    right = inner_width - left
    dest.write(f"/* {'-' * left}{text}{'-' * right} */\n\n")


def write_amalgamation(output: Path) -> None:
    if not PUBLIC_HEADER.is_file():
        raise AmalgamationError(f"public header not found: {PUBLIC_HEADER}")
    if not LICENSE_FILE.is_file():
        raise AmalgamationError(f"license file not found: {LICENSE_FILE}")

    sources = sorted(SOURCE_DIR.glob("*.c"))
    if not sources:
        raise AmalgamationError(f"no C source files found in {SOURCE_DIR}")

    private_headers = [
        path for path in collect_headers(sources)
        if path.suffix == ".h" and path != PUBLIC_HEADER.resolve()
    ]
    output.parent.mkdir(parents=True, exist_ok=True)

    license_text = LICENSE_FILE.read_text(encoding="utf-8").strip()
    with output.open("w", encoding="utf-8", newline="\n") as dest:
        dest.write("/*\n")
        dest.write(license_text)
        dest.write("\n*/\n\n")
        dest.write(f"/* Source commit: {source_commit()} */\n\n")
        dest.write("#ifndef APARSE_H\n#define APARSE_H\n\n")
        emit_file(dest, PUBLIC_HEADER)

        dest.write(f"\n#ifdef {IMPLEMENTATION_MACRO}\n\n")
        for path in private_headers:
            write_banner(dest, f"{path.relative_to(REPO_DIR)}")
            emit_file(dest, path)
        for path in sources:
            write_banner(dest, f"{path.relative_to(REPO_DIR)}")
            emit_file(dest, path)
        dest.write(f"\n#endif /* {IMPLEMENTATION_MACRO} */\n")
        dest.write("\n#endif /* APARSE_H */\n")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Generate a single-header distribution of the aparse library."
    )
    parser.add_argument(
        "-o",
        "--output",
        type=Path,
        default=Path("aparse.h"),
        help="output header path (default: ./aparse.h)",
    )
    args = parser.parse_args(argv)

    try:
        write_amalgamation(args.output)
    except (AmalgamationError, OSError) as error:
        parser.error(str(error))
    return 0


if __name__ == "__main__":
    sys.exit(main())
