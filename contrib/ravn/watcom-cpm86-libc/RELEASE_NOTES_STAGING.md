# Release notes — staging

Running draft of material to fold into the eventual public release notes for
the CP/M-86 Watcom clib work. Add items as they land; the final notes will be
cut from this file.

## Target platform clarifications

The clib and samples target **8086/80186 CP/M-86 family** operating systems,
but which BDOS features are required depends on the Watcom memory model:

- **Small (`-ms`) and medium (`-mm`) models — run on original DRI CP/M-86
  1.x (and any later-compatible superset).** The near heap is served entirely
  from a static array in DGROUP (see `port/lowlevel.c`); `__brk`/`sbrk` are a
  pure pointer bump inside that arena — no BDOS/syscall traffic. A .CMD owns
  its TPA outright (loader hands the program its whole memory region), so
  there is no per-grow "resize my segment" syscall to make.
- **Compact (`-mc`) and large (`-ml`) models — require Concurrent
  CP/M-86 (RC759 "Piccoline" and compatible).** Watcom's compact/large
  startup calls **BDOS function 128 (`M_ALLOC`)** at program startup to grab
  the far-heap segment. That call is part of the Concurrent CP/M-86 Memory
  Manager group (BDOS 128–132); it does **not** exist in original
  DRI CP/M-86 1.x, which has no runtime memory-allocation API — all memory
  a program owns is reserved by the loader from the `.CMD` group
  descriptors (see `option farheap=<size>` in wlink). On a system without
  the CCP/M memory manager, a compact- or large-model program would fail
  to initialise its far heap.

Project default target is the **RC759 (Concurrent CP/M-86)**, so all four
models are supported there.

## Tooling

### `cpm86run_unicorn.py`

New in this cycle:

- **BDOS fn 128 / 129 / 130 (`M_ALLOC` / `M_FREE` / `M_FREEALL`)**
  implemented. Backed by a bump allocator in the top of the 1 MB image
  (paragraphs 0xC000–0xF000, i.e. 192 KB–240 KB). This unblocks the
  compact- and large-model runtime-library regression matrix: all nine
  tests × four models (s/m/c/l) now pass under Unicorn as the independent
  CPU oracle, where previously c and l failed on all non-disk tests with
  empty output.
- **`--trace [N]` option** (default 64, `--trace 0` = unlimited) — dumps a
  ringbuffer of the last N executed instructions to stderr on exit, with
  CS:IP, raw bytes, Capstone disasm, all general-purpose registers, and
  all segment registers. BDOS calls are logged inline into the same
  stream. This is the diagnostic that pinpointed the missing `M_ALLOC`
  call on the first try after it was added.

### Retired

- **`cpm86run.py`** (the hand-written 8086 decoder) has been removed.
  `cpm86run_unicorn.py` is the sole in-tree Python runner; disk/file I/O
  is covered by `emu2`. Documentation references updated accordingly.

## Huge memory model (-mh)

**`__PIA` / `__PIS` now in `clibl.lib`** (huge model uses `clibl.lib`).
Watcom's huge memory model requires `__PIA` / `__PIS` (pointer-integer
arithmetic — far-pointer normalization using the 12-bit real-mode
`_HShift` constant) for programs that do pointer arithmetic on huge
pointers. These symbols were previously absent from the library, causing
huge-model `argv`-parsing programs to fail to link. `pia.obj` is now
assembled and archived alongside `pts.obj` / `hshift.obj`.

The test matrix is now **40 PASS / 0 FAIL / 2 SKIP** across all five
models (s/m/c/l/h), up from 39/0/3.

## Scope of Unicorn runner

`cpm86run_unicorn.py` is deliberately a **CPU + BDOS harness**, not a full
CP/M-86 machine. It covers the console/string group, the Concurrent CP/M
date/time calls (S_BDOSVER, T_SET, T_GET, T_SECONDS), and now the Memory
Manager group (M_ALLOC/M_FREE/M_FREEALL). Disk and file BDOS calls are
still unimplemented by design — `emu2` serves those in the test matrix.
The RC759 XIOS Int 28h fn 19 "16 ms counter" is intentionally not
emulated, because the real machine's XIOS does not maintain it either —
self-timing programs must use T_SECONDS.

## File and far-heap API fixes

The CP/M-86 auxiliary clib now releases `M_ALLOC`-backed far-heap segments
through BDOS `M_FREE`; it does not pass the loader-owned Extra group to
`M_FREE`. `O_TRUNC` without `O_CREAT` now fails with `ENOENT` when the target
does not exist. Direct `read`/`write` handles honor `O_TEXT` by translating
CRLF while `__qread`/`__qwrite` remain raw for the stdio layer. CP/M 3 LRBC
bounds text EOF scanning so zero-fill after the last data byte is not treated
as file content. The focused `owcc -bcpm86` regression matrix passes in all
five memory models, including text-I/O record-boundary cases.
