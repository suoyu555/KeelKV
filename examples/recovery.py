"""Reproduce a torn write in a disposable directory, leaving user files alone."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

cli = Path(sys.argv[1]).resolve()


def call(op, *args, expected=0):
    p = subprocess.run([cli, op, wal, *args], text=True, capture_output=True, timeout=10)
    print("$ keelkv", op, wal.name, *args)
    print((p.stdout + p.stderr).strip())
    if p.returncode != expected:
        raise RuntimeError(f"unexpected exit {p.returncode}")
    return p.stdout.strip()


with tempfile.TemporaryDirectory() as tmp:
    wal = Path(tmp) / "demo.wal"
    call("put", "x", "old")
    call("put", "x", "new")
    call("verify")
    print("\nSimulate a missing final byte in this disposable copy.")
    with wal.open("r+b") as stream:
        stream.truncate(wal.stat().st_size - 1)
    call("verify", expected=3)
    call("get", "x", expected=3)
    shutil.copyfile(wal, wal.with_suffix(".wal.bak"))
    print("\nBackup made. Discard only the incomplete last record.")
    call("repair-tail")
    call("verify")
    if call("get", "x") != "old":
        raise RuntimeError("unexpected value after repair")
