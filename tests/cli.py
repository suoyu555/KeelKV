"""Black-box tests. Independently encode the expected WAL with Python's zlib."""
import fcntl
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

cli = Path(sys.argv[1]).resolve()


def run(op, *args, code=0):
    p = subprocess.run([cli, op, path, *args], capture_output=True, timeout=10)
    if p.returncode != code:
        raise AssertionError((op, args, code, p.returncode, p.stdout, p.stderr))
    return p.stdout.decode().rstrip("\n")


def frame(key, value):
    data = key + (value or b"")
    length = 0xffffffff if value is None else len(value)
    header = struct.pack("<4sIII", b"AX01", len(key), length, zlib.crc32(data))
    return header + struct.pack("<I", zlib.crc32(header)) + data


def boundaries(base, last, deleted):
    full = base + last
    for cut in range(len(last) + 1):
        fragment = full[:len(base) + cut]
        path.write_bytes(fragment)
        partial = 0 < cut < len(last)
        if partial:
            report = run("verify", code=3)
            assert f"valid_bytes={len(base)} tail_bytes={cut}" in report
            run("get", "x", code=3)
            run("put", "x", "retry", code=3)
            assert path.read_bytes() == fragment
            assert run("repair-tail") == f"removed_bytes={cut}"
        assert path.read_bytes() == (full if cut == len(last) else base)
        if cut == len(last) and deleted:
            run("get", "x", code=2)
        else:
            assert run("get", "x") == ("new" if cut == len(last) else "old")
        run("put", "x", "again")
        assert run("get", "x") == "again"
    print("PASS", len(last) + 1, "cut positions for", "delete" if deleted else "put")


def refuse(data):
    path.write_bytes(data)
    run("verify", code=4)
    run("get", "x", code=4)
    run("repair-tail", code=4)
    assert path.read_bytes() == data


if not __debug__:
    raise RuntimeError("tests require Python assertions")
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp) / "case.wal"
    for cmd in ("verify", "repair-tail"):
        run(cmd, code=1)
    run("get", "x", code=1)
    run("del", "x", code=1)
    assert not path.exists()
    base = frame(b"x", b"old")
    last = frame(b"x", b"new")
    deletion = frame(b"x", None)
    run("put", "x", "old")
    run("put", "x", "new")
    run("del", "x")
    assert path.read_bytes() == base + last + deletion
    run("get", "x", code=2)
    assert run("repair-tail") == "removed_bytes=0"
    with path.open("rb") as held:
        fcntl.flock(held, fcntl.LOCK_EX)
        run("put", "x", "conflict", code=1)
        run("repair-tail", code=1)
        run("verify", code=1)
    assert path.read_bytes() == base + last + deletion
    print("PASS independent binary format, file modes and lock contention")
    boundaries(base, last, False)
    boundaries(base, deletion, True)
    for i in range(len(base + last)):
        bad = bytearray(base + last)
        bad[i] ^= 1
        refuse(bad)
    refuse(base + b"bad")
    for k, v in ((0, 2), (65537, 0), (1, 1048577)):
        h = struct.pack("<4sIII", b"AX01", k, v, 0)
        refuse(base + h + struct.pack("<I", zlib.crc32(h)))
    print("PASS 48 one-bit corruptions, bad prefix and 3 invalid length headers")
