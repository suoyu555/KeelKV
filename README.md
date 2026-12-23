# KeelKV

A lightweight C++17 key-value storage engine for exploring crash recovery and
testing storage correctness on Linux.

**v0.1.0-alpha** · Single-node prototype · [MIT license](LICENSE)

KeelKV keeps an append-only, checksummed log and rebuilds an ordered in-memory
index on startup. Its CLI can inspect a damaged log, report the last valid byte
offset and explicitly discard an incomplete suffix. Tests make these behaviors
reproducible with no external database or special hardware.

[中文入门](START-HERE.md) · [Architecture and file format](docs/storage-format.md) · [Roadmap](docs/03-milestones.md) · [Contributing](CONTRIBUTING.md)

## Quick start

Requirements: Linux, GNU Make, a C++17 compiler (GCC 11+ recommended), and
Python 3.8+. WSL2 can be used with a Linux-local filesystem. The build has no
third-party library dependencies.

```sh
make -j2
make demo
make test
```

The recovery demo runs in a disposable temporary directory. It writes `x=old`
and `x=new`, removes the last byte of the test log, inspects the boundary,
backs up the file and repairs the incomplete record.

```text
state=clean records=2 valid_bytes=48 tail_bytes=0
state=incomplete records=1 valid_bytes=24 tail_bytes=23
removed_bytes=23
state=clean records=1 valid_bytes=24 tail_bytes=0
old
```

## Features

- Persistent binary-safe C++ key-value API with an ordered in-memory index.
- Framed append-only log with independent header and payload CRC32 checks.
- Short-write handling and file synchronization before acknowledging updates.
- Explicit recovery of an incomplete final record, with the last valid offset.
- Refusal to repair a complete record whose checksum or length is invalid.
- Non-blocking exclusive advisory file locking to prevent competing opens.
- Deterministic randomized tests, process-death tests, byte-level fault
  injection and tests that trigger actual partial writes using file size limits.

## Command line

```sh
db=$(mktemp -d)/data.wal
build/keelkv put "$db" color blue
build/keelkv get "$db" color
build/keelkv put "$db" color green
build/keelkv verify "$db"
build/keelkv del "$db" color
```

| Command | Behavior |
| --- | --- |
| `put FILE KEY VALUE` | Append a value, creating FILE when needed |
| `get FILE KEY` | Open, replay and read a key |
| `del FILE KEY` | Append a deletion marker |
| `verify FILE` | Scan without modifying the file |
| `repair-tail FILE` | Explicitly truncate a recognized incomplete tail |

Exit codes: 0 success, 1 usage or system error, 2 missing key, 3 incomplete tail,
4 corrupt record. Only put creates a missing file. Get opens a regular store
with read/write access. Each operation acquires an exclusive advisory lock
and scans the log. The file must be a regular file on a local Linux filesystem.

**Recovery is destructive.** Stop writers, preserve an offline copy and inspect
the report first. Run `repair-tail` only when losing the incomplete suffix is
acceptable. A short header with a matching prefix cannot establish the cause
of damage. Never experiment on your only copy.

## Embed KeelKV

```cpp
#include "keelkv/store.hpp"

int main() {
    keelkv::Store db("example.wal");
    db.put("color", "blue");
    return db.get("color") == "blue" ? 0 : 1;
}
```

Save as example.cpp, then run:

```sh
g++ -std=c++17 -Iinclude example.cpp build/libkeelkv.a -o example
./example
```

Use one thread per instance, do not share handles across fork, and reopen after
a failed append. Keep the path and underlying file stable. Locks are advisory.
The library accepts keys of 1–65,536 bytes and values of 0–1,048,576 bytes,
including zero bytes. CLI argument lengths are limited by the shell and OS;
arguments cannot contain NUL.

## Write path and recovery

```mermaid
flowchart TD
    A["Store::put / erase"] --> B["Encode frame + CRC32"]
    B --> C["Append all bytes"]
    C --> D["fsync"]
    D --> E["Update in-memory map"]
    E --> F["Return success"]
    G["Open / verify"] --> H["Scan and validate frames"]
    H --> I["Replay or report first invalid offset"]
```

If a write fails, the current Store instance becomes unusable until reopened.
Complete frames are replayed in order. An incomplete tail blocks normal
opening until the operator chooses whether to repair it. Complete frames with
invalid checksums block repair. The on-disk format retains the original
`AX01` magic from the prototype.

See [storage-format.md](docs/storage-format.md) for the file layout, failure
model and design choices.

## Tests

```sh
make test
make demo
make sanitize
```

The suite includes 500 deterministic model operations, 47 frame-cut positions,
48 individual one-bit corruptions, process termination and partial-write
recovery. The tests are intended to demonstrate a reproducible correctness
baseline. See [validation notes](docs/04-validation.md) for actual runs and
limitations. GitHub Actions is configured to run the suite on Linux.

## Status and roadmap

The first alpha is a single-file, single-node storage prototype. All live keys
and values must fit in memory. Each mutation calls fsync and log history grows
without bound. Startup scans the entire log.

There is no compaction, transaction engine, replication, multi-threaded
access to one Store or distributed consensus. No claims are made about
production durability, sustained performance or recovery after real power
loss. Use temporary data for experiments.

| Milestone | Planned scope |
| --- | --- |
| 0.1 | Local log, recovery, inspection and fault tests |
| 0.2 | Storage statistics and reproducible recovery benchmarks |
| 0.3 | MemTable, sorted tables, manifest and recovery |
| 0.4 | Compaction and read/write amplification analysis |
| 0.5 | Single-shard Raft and deterministic fault simulation |
| 0.6 | Network transport and multi-process integration |

Milestones describe intended work. See [CHANGELOG](CHANGELOG.md) for released
features and [CONTRIBUTING](CONTRIBUTING.md) for small, testable contributions.

## License

KeelKV is available under the [MIT License](LICENSE).
