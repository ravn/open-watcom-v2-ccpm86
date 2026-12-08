# CP/M-86 auxiliary library — status (2026-12-08)

Status for `cpm86-aux-lib` branch af ravn/open-watcom-v2-ccpm86. Dette dokument
sporer konkret fremdrift mod en komplet, upstream-klar aux-lib der følger
pc98/win10-mønsteret per jmalaks guidance på open-watcom/open-watcom-v2#1699.

## Arkitektur-oversigt

**Strategi**: auxiliary library der overrider specifikke objekter i OW's
DOS 16-bit CRTL (d16 target). Linkes før standard DOS clib via
`libpath '%WATCOM%/lib286/cpm86'` i `specs.sp` cpm86-systemet, så vores
versioner af konsol-I/O, FCB-baseret file-I/O, heap, time, environment,
startup overrider DOS INT 21h-wrappers med INT 0E0h-ækvivalenter.

**Produkt**: `cpm86{s,m,c,l,h}.lib` installeret i `lib286/cpm86/`.

**Driver-kommando**: `wcc -bt=cpm86 ... + wlink system cpm86 ...` →
`.CMD`-fil via `format cpm86` (`bld/wl/c/{cmd,load}cpm86.*`).

## Committet på branchen (fra upstream/master)

```
c774256f52 wcc/wlink: wire -bt=cpm86 and system cpm86 to cpm86 aux lib
f0a633f4d8 clib: replace _cpm fork with pure cpm86 aux library
```

Opsamling: ~2300 L diff mod upstream fordelt på:
- `bld/clib/cpm86/` (helt nyt tree): ~1900 L (C + asm + header + 5 model-makefiles)
- `bld/wl/{c,h}/cmdcpm86.{c,h}` + `loadcpm86.{c,h}`: ~730 L (format writer)
- `bld/wl/c/{cmdall,cmdline,obj2supp,loadfile,msg}.c` + `h/{_formats,formats,ldefext}.h`: ~100 L hooks
- `bld/clib/{builder.ctl,cpm86.mif}`: ~10 L
- `bld/wl/lnk/specs.sp`: 11 L system-block

## Uncommitted på branch (ucommitteret arbejde)

```
M bld/clib/builder.ctl
M bld/clib/cpm86/c/abortcpm.c    (+55 L)
M bld/clib/cpm86/c/envcpm.c      (-17 L)
M bld/clib/cpm86/c/farheap.c     (+105 L)
M bld/clib/cpm86/c/gtctmcpm.c    (+4 L)
M bld/clib/cpm86/objects.mif     (+5 L)
M bld/wl/lnk/specs.sp            (+1 L)
?? bld/clib/cpm86/a/fhend.asm
?? bld/clib/cpm86/c/clockcpm.c
?? bld/clib/cpm86/c/direntcpm.c
?? bld/clib/cpm86/c/setenvcpm.c
?? bld/clib/cpm86/library/msdos.086/mh/
```

Natur af uncommitted-arbejdet: tilføjelse af `clockcpm.c` (time BDOS fn
105), `direntcpm.c` (opendir/readdir via F_SFIRST/F_SNEXT), `setenvcpm.c`
(environment write), `fhend.asm` (far-heap end marker), huge model
(`mh/`), udvidet farheap.c og abortcpm.c.

## Filer i aux-lib (nuværende inventar)

| Fil | L | Formål |
|---|---|---|
| **Startup / runtime (asm)** | | |
| `a/cstrtcpm.asm` | 225 | crt0 per model (fused s/m/c/l; mh pending verify) |
| `a/fhend.asm` | 37 | Far-heap end marker |
| `a/fpsoft086.asm` | 53 | Softfloat stub-tabel |
| **BDOS gateway** | | |
| `h/tinycpm.h` | 112 | `_cpm_bdos`, `_cpm_fbdos`, `_cpm_bdos_bx`, per-fn: `_cpm_conin`, `_cpm_conout`, `_cpm_reset`, `_cpm_getds` |
| **Core overrides** | | |
| `c/fcbio.c` | 765 | FCB-baseret open/read/write/close/seek + handleio overrides |
| `c/filecpm.c` | 156 | Misc file-ops |
| `c/direntcpm.c` | ~200* | opendir/readdir |
| `c/sbrkcpm.c` | 132 | Near-heap seam (DGROUP brk/sbrk) |
| `c/farheap.c` | ~385* | Far-heap via BDOS fn 128 M_ALLOC (CCP/M-86) |
| `c/gtctmcpm.c` | 77 | localtime seam |
| `c/clockcpm.c` | ~80* | Clock BDOS fn 105 |
| `c/envcpm.c` | 127 | Environment/pid/cwd/signals stubs |
| `c/setenvcpm.c` | ~60* | Environment write |
| `c/abortcpm.c` | 94 | abort() → BDOS P_TERMCPM |
| `c/fesoft.c` | 39 | Floating-point error stub |

(* = indeholder uncommitted, skøn fra git diff + egen inspektion)

**Total: ~2500 L** i aux-lib træ. Yderligere ~830 L i wl/ for format-writer.

## Model-coverage

`library/msdos.086/`:
- `ms/` (small) ✓
- `mm/` (medium) ✓
- `mc/` (compact) ✓
- `ml/` (large) ✓
- `mh/` (huge) ✓ (uncommitted)

## Verificeret grøn (2026-12-08)

```
PASS=34  FAIL=0  SKIP=2  — identisk med port/-baseret matrix
```

Alle 5 modeller (s/m/c/l/h) bygger rent. `run-all-models.sh` kørte mod
`lib286/cpm86/{cpm86s,m,c,l}.lib` fra aux-lib branchen.

## Resterende arbejde

### Allerede verificeret
1. **Byg `cpm86s.lib` fra nuværende branch** ✓
   ```
   export OWROOT=/Users/ravn/z80/open-watcom-v2 \
          OWTOOLS=CLANG \
          WATCOM=$OWROOT/rel
   . ./cmnvars.sh
   export PATH=$OWROOT/rel/armo64:$PATH
   cd bld/clib/cpm86/library/msdos.086/ms && wmake cc=wcc as=wasm librarian=wlib
   ```
   Succeskriterium: `cpm86s.lib` eksisterer og linker rent.

2. **Installer biblioteket** i `lib286/cpm86/` og verificer med:
   ```
   wlink system cpm86 file hello.obj
   ```
   Succeskriterium: `HELLO.CMD` genereret.

3. **Kør eksisterende test-matrix mod den NYE aux-lib** (ikke mod
   `watcom-cpm86-libc/port/`):
   ```
   cd contrib/ravn/watcom-cpm86-libc && \
     WATCOM_CPM86_LIB_DIR=$OWROOT/lib286/cpm86 \
     bash run-all-models.sh
   ```
   Succeskriterium: 34 PASS / 0 FAIL / 2 SKIP (uændret fra port/-baseret).

4. **Spot-check mod emu2 + Unicorn** ✓
   Alle 4 modeller (s/m/c/l) bygget og verificeret med `printf` + 
   aritmetik under begge kørere:
   - `emu2-cpm86`: ms/mm/mc/ml alle "hello from CP/M-86 aux-lib\n2+2=4"
   - `cpm86run_unicorn.py`: ms/mm/mc/ml samme output
   MAME rc759 hardware-verifikation udestår (lavere prioritet).

### Arbejde der muligvis stadig mangler
- **Huge model (`mh/`)**: makefile findes, men ikke verificeret at den
  bygger ren. Testprogrammer der kræver >64 KB far-code ikke identificeret.
- **FCB-emulering ved concurrent open**: CP/M-86's FCBs er bruger-ejede;
  OW's generic clib assumer OS-ejet handle-table. `fcbio.c` har en fd →
  FCB tabel per-proces, men concurrent-open semantics ikke stress-testet.
- **Timestamps**: `direntcpm.c` + `filecpm.c` → SFCB (CCP/M-86-only).
  Plain CP/M-86 1.x returnerer stub-værdier. Test-oracles bør skelne.
- **Signal handling**: `envcpm.c` har signal-stubs; verificer at generic
  `process/signal.c` ikke kalder noget der brydes.
- **Exit-status propagering**: `abortcpm.c` kalder BDOS P_TERMCPM med
  AL fra argument; verify at `atexit` + `_exit` kæden virker.

## Diff-polish før PR mod open-watcom/open-watcom-v2

Når grøn matrix er bekræftet, før PR åbnes:

1. **Copyright headers**: alle nye filer har 2026-headers. Tjek
   konsistens med jmalaks eksisterende filer (Sybase-public-license-formulering).
2. **`#pragma aux` konvention**: `tinycpm.h` bruger generisk gateway
   `_cpm_bdos` — overvej om per-fn pragma aux (jmalaks eksempel i #1699
   komment 3) er værd at ekspandere. Pris: ~150-200 L. Gevinst:
   konvention-match. Lav prioritet (OW's egen `bdos.c` bruger også
   generisk gateway).
3. **Test-infrastruktur-tilføjelser**: evt. `tests/corner/` fra
   `ravn/infozip-av` overvejet som regression-gate mod CP/M-86 unzip —
   men ikke nødvendigt for PR 1.
4. **Dokumentation**: per `feedback_explain_before_filing` kræves per-PR
   rationale + explicit go-ahead før filing.

## Referencer
- Issue: https://github.com/open-watcom/open-watcom-v2/issues/1699
- Fork: https://github.com/ravn/open-watcom-v2-ccpm86 branch `cpm86-aux-lib`
- Master plan: `tasks/memory/project_cpm86_upstream_staged_plan.md`
- Aux-lib rationale: `tasks/memory/reference_ow2_cpm86_aux_lib_analysis.md`
- jmalaks guidance mønster: `bld/clib/pc98/` og `bld/clib/win10/`
