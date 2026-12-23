# Storage and recovery in KeelKV 0.1

## Components

| Component | Responsibilities |
| --- | --- |
| `include/keelkv/store.hpp` | Public API, errors and inspection reports |
| `src/store.cpp` | Ordered in-memory index; append before index update |
| `src/log.cpp` | Framing, checksums, locking, file I/O, replay and repair |
| `src/main.cpp` | CLI commands and exit codes |
| `tests/` | API and independent black-box verification |

## AX01 record format

All integers are unsigned 32-bit little-endian. A frame is an exact 20-byte
header followed by the key and value, with no padding.

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | ASCII AX01 magic |
| 4 | 4 | Key length K |
| 8 | 4 | Value length V or 0xffffffff for deletion |
| 12 | 4 | CRC32 of key followed by value (key only for deletion) |
| 16 | 4 | CRC32 of header bytes 0 through 15 |
| 20 | K | Key bytes |
| 20 + K | V or zero | Value bytes, absent for deletion |

CRC32 uses the IEEE polynomial, compatible with Python zlib.crc32.
Enforce length bounds only after the header has been validated.

Replay starts at byte zero. A validated frame advances the last valid offset;
the latest put replaces the value and a deletion removes it. Opening a store
with an incomplete or corrupt suffix returns an error.

## Persistence and failure handling

Open a regular file with an exclusive non-blocking flock. Create mode also
synchronizes the parent directory. Append with O_APPEND and retry interrupted
or partial writes until the whole frame has been written, then run fsync.
Only then update the in-memory map and acknowledge the API call.

A write or fsync failure leaves the outcome uncertain. The handle is
invalidated and must be reopened. In particular, a failed operation might
have persisted a complete frame.

| Observation | Report | Normal opening | Explicit repair |
| --- | --- | --- | --- |
| Ends exactly at a frame boundary | clean | Allowed | No change |
| Partial header with matching magic prefix or valid full header but short payload | incomplete | Rejected | Truncate to last valid offset and fsync |
| Invalid magic, complete header, checked length or complete payload CRC | corrupt | Rejected | Refused |

Preserve an offline backup before repair. An incomplete suffix could arise
from other forms of damage; no forensic cause is inferred by the parser.
CRC32 detects many accidental corruptions. It cannot detect all possible
changes, verify authenticity or prove that complete records were never lost.

## Scope of the failure model

Tests simulate process death via SIGKILL, physical file size limits, controlled
truncation and individual one-bit corruptions. These are reproducible
experiments, not real power-loss or device-failure tests. The program assumes
a compatible local Linux filesystem and cooperating readers and writers, with
no external path replacement or modification while a store is open.

Future compaction requires a new locking and publication strategy. Distributed
replication will also require distinguishing local durability from quorum
commit. These are planned work.
