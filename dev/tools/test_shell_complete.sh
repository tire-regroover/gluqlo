#!/bin/bash
# Drive the bash completion script the way readline does: set COMP_WORDS /
# COMP_CWORD, call _gluqlo, inspect COMPREPLY. Needs ./gluqlo built (the
# completion asks it for -effect list).
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
export PATH="$ROOT:$PATH"
source /usr/share/bash-completion/bash_completion 2>/dev/null || true
source "$ROOT/assets/gluqlo.bash"

failures=0
try() {  # try "expected substring" words... (last word = cur)
  local expect="$1"; shift
  COMP_WORDS=("$@")
  COMP_CWORD=$(( ${#COMP_WORDS[@]} - 1 ))
  COMP_LINE="${COMP_WORDS[*]}"
  COMP_POINT=${#COMP_LINE}
  COMPREPLY=()
  _gluqlo
  local joined="${COMPREPLY[*]}"
  if [[ "$joined" == *"$expect"* ]]; then
    echo "ok    ${COMP_WORDS[*]} -> $joined"
  else
    echo "FAIL  ${COMP_WORDS[*]} -> '$joined' (wanted '$expect')"
    failures=$((failures + 1))
  fi
}

try "-effect"        gluqlo -ef
try "-root"          gluqlo -ro
try "fish"           gluqlo -effect fi
try "fractal"        gluqlo -effect fra
try "list"           gluqlo -effect l
try "retro,fish"     gluqlo -effect retro,fi
try "fish:22"        gluqlo -effect fish:2
try "retro:5"        gluqlo -info retro:5
try "random"         gluqlo -seed r
try "1920x1080"      gluqlo -r 19
try "30"             gluqlo -pause 3

if (( failures )); then echo "FAILED: $failures"; exit 1; fi
echo "ALL PASS"