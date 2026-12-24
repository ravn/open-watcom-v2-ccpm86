# CP/M-86 auxiliary-library regression tests

`run.sh` builds each probe with the real `owcc -bcpm86` driver and runs it
under emu2 in the small, medium, compact, large, and huge models. The tests
cover far-heap release, `O_TEXT` handle I/O, and `O_TRUNC` on a missing file.

Run with `bash run.sh`. Override `OW`, `OW_TOOLBIN`, `OWCC`, or `EMU2` when
using a non-default toolchain location. Build and run logs are kept under the
workspace's `scratch/tmp/`.
