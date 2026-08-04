#!/usr/bin/env python3

"""Check that documented command transcripts still produce their stated output.

Two markdown files are checked this way:

    README.md            - the documentation; its examples must stay truthful
    tests/regression.md  - the regression corpus; edge cases the README omits

In both, each ```bash block may hold one or more transcripts: a line starting
with "$ " is a command, and the lines after it up to the next "$ " (or the end
of the block) are the output it is documented as producing. Every command runs
in the directory holding the built tinyp_tool, so it invokes "./tinyp_tool".

A fenced block with no "$ " line is prose rather than a transcript (the build
instructions, for instance) and is skipped, which is how a command can be shown
without being run.

Usage:
    scripts/check_transcripts.py [--file FILE ...] [--bindir DIR] [-v]

Exit status is 0 when every transcript reproduces, 1 otherwise.
"""

import argparse
import difflib
import subprocess
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_BINDIR = REPO_ROOT / "build" / "out" / "bin"
DEFAULT_FILES = [REPO_ROOT / "README.md", REPO_ROOT / "tests" / "regression.md"]
PROMPT = "$ "
TIMEOUT_SECONDS = 30


def parseTranscripts(text):
    """Yield (lineNumber, command, expectedOutput) for every transcript found."""
    inBlock = False
    command = None
    commandLine = 0
    output = []

    for lineNumber, line in enumerate(text.splitlines(), start=1):
        stripped = line.strip()

        if not inBlock:
            if stripped == "```bash":
                inBlock = True
            continue

        if stripped == "```":
            if command is not None:
                yield commandLine, command, "\n".join(output).rstrip()
            inBlock = False
            command = None
            output = []
            continue

        if line.startswith(PROMPT):
            if command is not None:
                yield commandLine, command, "\n".join(output).rstrip()
            command = line[len(PROMPT):]
            commandLine = lineNumber
            output = []
        elif command is not None:
            output.append(line)


def runCommand(command, bindir):
    """Run one documented command, returning its combined output."""
    # The transcripts are shell pipelines ("echo ... | ./tinyp_tool ..."), so a
    # shell is required to reproduce them as written.
    try:
        completed = subprocess.run(
            command,
            shell=True,
            cwd=bindir,
            capture_output=True,
            text=True,
            timeout=TIMEOUT_SECONDS,
        )
    except subprocess.TimeoutExpired:
        return None

    return (completed.stdout + completed.stderr).rstrip()


def report(name, lineNumber, command, expected, actual):
    print(f"FAIL  {name}:{lineNumber}: {command}")
    if actual is None:
        print(f"      timed out after {TIMEOUT_SECONDS}s")
        return
    diff = difflib.unified_diff(
        expected.splitlines(),
        actual.splitlines(),
        fromfile="documented",
        tofile="actual",
        lineterm="",
    )
    for diffLine in diff:
        print(f"      {diffLine}")


def checkFile(path, bindir, verbose):
    """Check one file, returning (checked, failed, executed)."""
    name = path.relative_to(REPO_ROOT) if path.is_relative_to(REPO_ROOT) else path
    checked = failed = executed = 0

    for lineNumber, command, expected in parseTranscripts(path.read_text()):
        actual = runCommand(command, bindir)

        if not expected:
            # A command shown without its output; running it is all we can check.
            executed += 1
            if verbose:
                print(f"RAN   {name}:{lineNumber}: {command}")
            continue

        checked += 1
        if actual == expected:
            if verbose:
                print(f"ok    {name}:{lineNumber}: {command}")
        else:
            failed += 1
            report(name, lineNumber, command, expected, actual)

    return checked, failed, executed


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--file", type=Path, action="append", dest="files",
                        help="markdown file to check (repeatable; "
                             "default: README.md and tests/regression.md)")
    parser.add_argument("--bindir", type=Path, default=DEFAULT_BINDIR,
                        help=f"directory holding tinyp_tool (default: {DEFAULT_BINDIR})")
    parser.add_argument("-v", "--verbose", action="store_true",
                        help="list every transcript, not just the failures")
    args = parser.parse_args()

    files = args.files if args.files else DEFAULT_FILES

    tool = args.bindir / "tinyp_tool"
    if not tool.is_file():
        sys.exit(f"no tinyp_tool at {tool} - build first: cmake -S . -B build && cmake --build build")

    checked = failed = executed = 0

    for path in files:
        if not path.is_file():
            sys.exit(f"no such file: {path}")
        fileChecked, fileFailed, fileExecuted = checkFile(path, args.bindir, args.verbose)
        checked += fileChecked
        failed += fileFailed
        executed += fileExecuted

    summary = f"{checked - failed}/{checked} transcripts reproduce"
    if executed:
        summary += f", {executed} ran without documented output"
    print(summary)

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
