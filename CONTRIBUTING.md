# Contributing to QNU 0.1

## Ground rules

- Keep QNU independent: do not copy code from existing kernels.
- Respect the MPL-2.0 license in [LICENSE](LICENSE).
- Prefer small, focused changes with a clear rationale.
- Do not describe unfinished features as stable or complete.

## Workflow

`main` is protected: direct pushes are rejected. Use a topic branch and a pull request.

```sh
git checkout -b fix/my-change
# edit, build, test
git commit -m "fix: describe the change"
git push -u origin fix/my-change
gh pr create --base main --head fix/my-change --title "..." --body "..."
```

When a PR fixes an issue, include `Fixes #123` in the PR body so the issue closes automatically on merge.

## Before submitting

1. Build: `make ARCH=x86_64` — see [BUILDING.md](BUILDING.md).
2. Run the boot smoke test where possible: `./scripts/test_boot.sh`.
3. Run the relevant userland test (`testabi`, `testfork`, `testsig`) when touching syscalls, processes or signals — see [docs/TESTING.md](docs/TESTING.md).
4. Include reproduction steps and serial logs in the PR description for low-level changes.

## Code conventions

- **C11**: freestanding, `-fno-pic`, explicit fixed-width types, clear error paths.
- **Rust**: `no_std`, `panic=abort`, explicit `extern "C"` exports for C callers; keep structs `#[repr(C)]` when shared with C headers.
- **Zig**: freestanding naked functions for low-level stubs; keep ABI comments accurate when frame layouts change.
- **Architecture code**: place it under `kernel/arch/<arch>/`; x86_64 is the only supported target in 0.1.
- **Headers**: keep C struct layouts and Rust `repr(C)` structs in sync, especially `kernel/include/qnu/vfs.h` and `kernel/rust/src/vfs.rs`.

## Commit messages

Use short conventional-style subjects, for example `fix: ...`, `feat: ...`, `docs: ...`, `test: ...`. Reference issues in the PR body rather than hiding context in a commit subject.

## Reporting problems

Open an issue with the QEMU command, serial log, build command and tool versions. Mark security-relevant findings clearly.
