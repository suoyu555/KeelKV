# Changelog

## v0.1.0-alpha — initial public release candidate

### Added

- C++17 static library and standalone Linux CLI.
- Persistent put, get and delete with binary-safe library strings.
- AX01 append-only frames, CRC32 checks, fsync and replay on startup.
- Read-only verification, recovery reports and explicit incomplete-tail repair.
- Exclusive advisory file locks and invalidation after failed writes.
- Deterministic model tests, process-death tests, file-size-limit short-write
  tests, and corruption and truncation regression tests.
- Build, architecture, contribution and recovery documentation.
- MIT license and GitHub Actions configuration.

### Limitations

- Single node, one thread per Store instance, all live data in memory.
- Unlimited log growth; full replay on every open; no compaction.
- No transactions, replication, distributed consensus or network API.
- No real power-loss or production durability validation.

The on-disk AX01 encoding is preserved from the earlier local prototype.
