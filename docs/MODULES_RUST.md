# Rust kernel modules — clean-room policy and roadmap

QNU's Rust layer (`kernel/rust/src/`) grows by **clean-room
reimplementation**: we study the *concepts*, public specifications and
on-disk/wire formats of established kernels, then write original Rust
code with QNU's own APIs. We never copy source code from:

| Source | Licence of its code | What we take | What we never take |
|---|---|---|---|
| Linux | GPLv2 | subsystem concepts, syscall ABI shapes already in use | code, driver implementations |
| FreeBSD | BSD-2/3-Clause | VFS/netstack design ideas, UFS on-disk format facts | code |
| OpenBSD | BSD | hardening ideas (W^X, privilege separation concepts) | code |
| NetBSD | BSD-2-Clause | device-model/HAL portability ideas | code |
| XNU (Mach/BSD) | APSL/BSD-family | Mach port *concept*, VM object concept | code |
| DragonFly BSD | BSD | HAMMER2 design literature, SMP concepts | code |
| Fuchsia Zircon | BSD-3-Clause | handles/objects/ports concepts | code |
| seL4 | GPLv2 (mostly) | capability model concepts | code |

On-disk formats (UFS superblocks, FAT, GPT) and wire protocols are
factual interfaces: implementing a parser from the published layout is
interoperability, not copying. Every module below is original QNU code
under MPL-2.0. When a format detail is taken from a specification, the
spec is named in the module header.

## Module map (requested kernel → QNU status)

| Reference kernel | Area requested | QNU status |
|---|---|---|
| Linux | Scheduler | Existing C round-robin scheduler (PIT tick). Priority/class scheduler not started — see roadmap |
| Linux | Memory management | C PMM/VMM/heap exist (bitmap PMM, 4-level VMM, free-list heap). VM-object layer not started |
| Linux | VFS | Rust RAMFS VFS + FAT32 (root-dir) exist; see AUDIT.md for limits |
| Linux | Drivers | Rust AHCI/NVMe/virtio-blk/ramdisk exist (NVMe SQE fixed, unverified on HW); USB transfers unimplemented |
| FreeBSD | VFS | Same Rust VFS as above |
| FreeBSD | UFS | **Not started.** Next filesystem candidate (read-only parser first) |
| FreeBSD | ZFS integration | **Not started.** Multi-month project; deferred deliberately |
| FreeBSD | Networking | C net.c exists but is never initialized; Rust TCP/IP stack not started |
| OpenBSD | Security, syscall, memory protection | NX/SMEP + page-table uaccess validation exist (C). Capability-rights model now in Rust (`caps.rs`, below) |
| NetBSD | HAL, portability, drivers | Minimal HAL shims in Rust (`lib.rs`); aarch64/riscv64 trees are scaffolds only |
| XNU | Mach IPC, VM, BSD layer | **IPC ports/channels implemented in Rust this round** (`ipc.rs`); Mach VM objects not started |
| DragonFly | HAMMER2, SMP, architecture | **Not started.** HAMMER2 is out of scope until a persistent FS (UFS) works; SMP AP bring-up currently disabled |
| Zircon | Handles, objects, IPC, capabilities | **Handle/capability tables + channels/ports implemented this round** (`caps.rs`, `ipc.rs`) |
| seL4 | Capability system, isolation | Capability *tokens* implemented (`caps.rs`); per-process capability spaces are the next step (see limitations) |

## Implemented this round: `caps.rs` + `ipc.rs`

Clean-room Zircon/seL4/Mach concepts, original QNU design:

- **Capability tables** (`caps.rs`): 4 tables × 64 slots. Handles are
  32-bit unforgeable tokens `(table | generation | index)`; generation
  defeats stale-handle reuse. Rights: READ/WRITE/EXECUTE/DUPLICATE/
  TRANSFER. `duplicate` mints subset-rights handles; `transfer` moves
  a handle between tables; `revoke`/`close` invalidate immediately.
  Object types: channel, port, memory, process, VM object, file.
- **IPC channels** (`ipc.rs`): connected endpoint pairs with bounded
  ring queues (8 messages/direction, 64-byte payloads), peer-closed
  detection via per-side endpoint refcounts. Endpoints must be
  duplicated/closed through the IPC layer to keep counts accurate.
- **IPC ports**: bounded message queue (16) + signal bitmask,
  `port_signal` / `port_wait_clear`.
- Every operation capability-checks type + rights. Errors map to Linux
  errno values at the C ABI (`qnu_caps_*`, `qnu_ipc_*`, ready for the
  syscall layer; syscall numbers are **not yet allocated** — that is
  the next integration step, together with per-process tables).
- Non-blocking v1: empty/full queues return EAGAIN/ENOSPC. Blocking
  integration with the scheduler (sleep/wake) comes with syscall wiring.
- **Verification:** host-side test harness (the two modules compiled
  standalone on the host: selftest + transfer/wrong-type/full/oversize/
  revoke checks — PASS) and an in-kernel boot selftest
  (`[CAPS/IPC] capability + IPC selftest PASS` in the QEMU boot log).

Known limitations (documented in module headers): kernel-global tables
(not per-process), no locking (single scheduled CPU), raw caps-level
duplicate/transfer of endpoints bypasses IPC refcounting.

## Roadmap (dependency order, honest sizing)

1. **Syscall wiring for caps/ipc** + per-process capability tables
   (map table→`proc_t`). Small; unblocks userspace IPC once Ring-3
   fetch (AUDIT P0-0) is fixed.
2. **Blocking IPC** integrated with poll/scheduler wakeups.
3. **HAL trait layer** in Rust (NetBSD-style device model): unify block/
   net/char device registration behind traits; prerequisite for more
   drivers without C/Rust duplication.
4. **UFS read-only parser** (FreeBSD UFS1/2 on-disk layout from spec):
   mount + lookup + read, host-tested against generated images.
   HAMMER2 and ZFS remain deferred until UFS + block-layer trust
   (cache invalidation, write-error propagation) are done.
5. **Rust networking**: start from UDP/IPv4 over virtio-net with the
   existing C frame layer or a Rust driver; wire socket syscalls.
6. **Priority scheduler** (Linux CFS *concepts*: vruntime fairness —
   original implementation, no code) only after SMP exists; today a
   single CPU with round-robin is not the bottleneck.
7. **VM objects** (XNU/Zircon concept): page-backed objects shared via
   capabilities — design depends on (1).
