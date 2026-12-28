#!/usr/bin/env python3
"""The CLI's three surfaces must agree: -help, the man page, and the shell
completions. Every public flag in -help must appear in the man page and in
both completion scripts; the completions must not offer flags the binary
rejects. Private flags (-new, -unreleased) are deliberately absent from
-help and the completions, so they are excluded here.

Usage: python3 dev/tools/test_cli_docs.py   (run from the repo root, after make)
"""
import re
import subprocess
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent.parent
PRIVATE = {"-new", "-unreleased"}


def real_flags():
    out = subprocess.run([str(REPO / "gluqlo"), "-help"], capture_output=True,
                         text=True, env={"SDL_VIDEODRIVER": "dummy", "PATH": "/usr/bin:/bin"})
    flags = set()
    for line in (out.stdout + out.stderr).splitlines():
        m = re.match(r"\s+(-[a-z0-9][a-z0-9-]*)", line)
        if m:
            flags.add(m.group(1))
    return flags - PRIVATE


def completion_flags(path):
    text = path.read_text()
    return set(re.findall(r"(?<![\w-])(-[a-z0-9][a-z0-9-]*)", text))


def man_flags(path):
    text = path.read_text()
    # .B \-flag or .BI \-flag " ARG" — the man page escapes every dash, so
    # \-no\-info\-desc is one flag. Capture the whole escaped run, then
    # unescape the interior dashes.
    found = set()
    for run in re.findall(r"\\-([a-z0-9]+(?:\\-[a-z0-9]+)*)", text):
        found.add("-" + run.replace("\\-", "-"))
    return found


def main():
    real = real_flags()
    if not real:
        print("FAIL: could not read -help output (build first?)")
        return 1
    bash = completion_flags(REPO / "assets" / "gluqlo.bash")
    zsh = completion_flags(REPO / "assets" / "_gluqlo")
    man = man_flags(REPO / "assets" / "gluqlo.1")
    bad = 0
    for name, have in (("bash completion", bash), ("zsh completion", zsh),
                       ("man page", man)):
        missing = sorted(real - have)
        if missing:
            print(f"FAIL: {name} missing: {' '.join(missing)}")
            bad += 1
        else:
            print(f"ok    {name} covers all {len(real)} public flags")
    # Completions must not offer flags the binary does not know. The bash
    # script mentions shell-internal tokens (-x, -v etc.) in its helper code;
    # only check the opts list and the zsh spec lines.
    bash_opts = set(re.findall(r"(-[a-z][a-z0-9-]*)",
                    re.search(r'local opts="([^"]+)"',
                              (REPO / "assets" / "gluqlo.bash").read_text(),
                              re.S).group(1)))
    zsh_opts = set(re.findall(r"'(-[a-z][a-z0-9-]*)\[",
                              (REPO / "assets" / "_gluqlo").read_text()))
    for name, offered in (("bash completion", bash_opts), ("zsh completion", zsh_opts)):
        extra = sorted(offered - real - {"--help"})
        if extra:
            print(f"FAIL: {name} offers unknown flags: {' '.join(extra)}")
            bad += 1
        else:
            print(f"ok    {name} offers no unknown flags")
    print("CLI DOC TESTS PASSED" if not bad else f"CLI DOC TESTS FAILED ({bad})")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())