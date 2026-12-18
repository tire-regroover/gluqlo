#!/usr/bin/env python3
"""Check diagnostic colors and redirected output."""
import os
from pathlib import Path
import subprocess

exe = Path(__file__).resolve().parents[2] / "gluqlo"
env = os.environ.copy()
env.update(TERM="xterm", LC_ALL="C")
env.pop("NO_COLOR", None)
command = [str(exe), "-effect", ""]

result = subprocess.run(command, env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
assert result.returncode == 1
assert result.stdout == b""
assert result.stderr == b"-effect needs at least one effect name\n"

if os.name == "posix":
    import pty

    def run_terminal(environment, args=command):
        master, slave = pty.openpty()
        try:
            result = subprocess.run(args, env=environment, stdout=subprocess.PIPE, stderr=slave)
        finally:
            os.close(slave)
        try:
            output = os.read(master, 65536).replace(b"\r\n", b"\n")
        finally:
            os.close(master)
        return result, output

    result, output = run_terminal(env)
    assert result.returncode == 1 and result.stdout == b""
    assert output == b"\x1b[31m-effect needs at least one effect name\n\x1b[0m"

    result, output = run_terminal({**env, "NO_COLOR": "1"})
    assert result.returncode == 1 and output == b"-effect needs at least one effect name\n"
    result, output = run_terminal({**env, "NO_COLOR": ""})
    assert result.returncode == 1 and output.startswith(b"\x1b[31m")
    result, output = run_terminal({**env, "TERM": "dumb"})
    assert result.returncode == 1 and output == b"-effect needs at least one effect name\n"

    result, output = run_terminal({**env, "LC_ALL": "gluqlo_invalid_locale"})
    assert result.returncode == 1
    assert b"\x1b[33mUnable to set the date locale" in output
    assert b"\x1b[31m-effect needs at least one effect name" in output

result = subprocess.run([str(exe), "-effect", "list"], env=env, capture_output=True)
assert result.returncode == 0 and result.stderr == b"" and b"\x1b" not in result.stdout
print("Diagnostic color checks passed.")
