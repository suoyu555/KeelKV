# Contributing to KeelKV

KeelKV is an early-stage storage engine and recovery experiment. Contributions
that improve correctness, explain a design tradeoff, add a reproducible test or
make the project easier to build are welcome.

## Local development

On Linux, build and check:

```sh
make -j2 test
make demo
make sanitize
```

If a restricted execution environment prevents LeakSanitizer from starting,
run `ASAN_OPTIONS=detect_leaks=0 make sanitize` locally and report the
limitation. CI retains the default leak checks.

## Issues

For a bug report, include your OS, filesystem and compiler, the exact
commands, expected and actual output, and a minimal reproduction with
disposable data. For a randomized failure, provide the seed and operation
history when possible. Do not upload private database files.

## Pull requests

- Focus on one change and explain why it is needed.
- Add or update a regression test for a behavioral change.
- Keep format and recovery semantics documented.
- Report tests actually run, including failures and environment restrictions.
- Keep performance claims reproducible with workload and machine details.
- For major feature or on-disk format changes, open a design discussion first.

Code and documentation contributions are intended to be made under the
repository's MIT license. Avoid submitting code or data that you do not have
permission to share.

A good first issue is adding a count of committed deletion frames to the
read-only verify report, with tests for deletes, overwrites and incomplete
tails. See the [milestones](docs/03-milestones.md).
