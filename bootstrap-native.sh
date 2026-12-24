#!/usr/bin/env bash
# bootstrap-native.sh - rebuild every b*.exe bootstrap tool natively on the host
#
# Rationale: ./build.sh boot only runs `wmake -h -f ../binmake bootstrap=1`
# (no explicit target) in each bld/*/binbuild/, and wmake silently exits 0 in
# that form. The Linux-x64 b*.exe binaries shipped in build/binbuild/ were
# built elsewhere.  This script enumerates each binbuild/, picks the correct
# target names (from the existing .exe filenames in the binbuild dir, which
# were produced by a prior successful build), and rebuilds + installs them
# in build/binbuild/.

cd "$(dirname "$0")"
OWROOT=$(pwd)
. ./setvars.sh >/dev/null 2>&1

LOGDIR="$OWROOT/scratch/bootstrap-native-logs"
mkdir -p "$LOGDIR"

# Build order follows bld/builder.ctl.  First the cheap tool-chain, then
# every other binbuild/.  The order matters: bwrc needs optencod; bwlink
# needs bwrc; wcpp/bowcc need the lot.
ORDER=(
    # Stage 1: foundations (no external deps)
    bld/watcom/binbuild
    bld/pmake/binbuild
    bld/builder/binbuild
    bld/git/binbuild
    bld/lib_misc/binbuild
    bld/fe_misc/binbuild
    bld/cpp/binbuild
    bld/yacc/binbuild
    # Stage 2: core libs (consumed by downstream tools)
    bld/orl/binbuild
    bld/wres/binbuild
    bld/dwarf/dw/binbuild
    bld/owl/binbuild
    bld/cfloat/binbuild
    bld/cg/intel/i86/binbuild
    bld/cg/intel/386/binbuild
    bld/cg/risc/axp/binbuild
    bld/cg/risc/mps/binbuild
    bld/cg/risc/ppc/binbuild
    # Stage 3: tools that link against Stage 2 libs
    bld/wmake/binbuild
    bld/nwlib/binbuild
    bld/wstrip/binbuild
    bld/rc/rc/binbuild
    bld/re2c/binbuild
    bld/as/binbuild
    bld/wasm/binbuild
    bld/wl/binbuild
    bld/cc/i86/binbuild
    bld/cc/386/binbuild
    bld/cc/axp/binbuild
    bld/cc/mps/binbuild
    bld/cc/ppc/binbuild
    bld/plusplus/i86/binbuild
    bld/plusplus/386/binbuild
    bld/plusplus/axp/binbuild
    bld/wcl/owcc/binbuild
    bld/wcl/binbuild
    bld/dmpobj/binbuild
    bld/ndisasm/binbuild
    bld/ssl/binbuild
    bld/omftools/binbuild
    # Stage 4: everything else
    bld/bmp2eps/binbuild
    bld/whpcvt/binbuild
    bld/parsedlg/binbuild
    bld/hcdos/binbuild
    bld/hcwin/binbuild
    bld/testutil/binbuild
    bld/wipfc/binbuild
    bld/wgml/binbuild
)

pass=0; fail=0; skip=0
FAILED=()

for d in "${ORDER[@]}"; do
    full="$OWROOT/$d"
    if [ ! -d "$full" ]; then
        echo "SKIP $d (no dir)"; skip=$((skip+1)); continue
    fi
    # Collect targets: prefer explicit per-dir override, then *.map files
    # (survive rm -f *.obj *.exe), then any surviving *.exe as last resort.
    case "$d" in
        bld/watcom/binbuild)    targets="clibext.lib clibexts.lib" ;;
        bld/wl/binbuild)        targets="bwlink.exe" ;;
        bld/owl/binbuild)       targets="owl.lib" ;;
        bld/orl/binbuild)       targets="orl.lib" ;;
        bld/wres/binbuild)      targets="wres.lib" ;;
        bld/cfloat/binbuild)    targets="cf.lib" ;;
        bld/cg/intel/i86/binbuild)   targets="cgi86.lib cgi86osx.lib" ;;
        bld/cg/intel/386/binbuild)   targets="cg386.lib cg386osx.lib" ;;
        bld/cg/risc/axp/binbuild)    targets="cgaxp.lib cgaxposx.lib" ;;
        bld/cg/risc/mps/binbuild)    targets="cgmps.lib cgmpsosx.lib" ;;
        bld/cg/risc/ppc/binbuild)    targets="cgppc.lib cgppcosx.lib" ;;
        bld/wmake/binbuild)     targets="wmk.exe" ;;
        bld/wasm/binbuild)      targets="bwasm.exe" ;;
        bld/ndisasm/binbuild)   targets="wdis.exe" ;;
        bld/wgml/binbuild)      targets="wgml.exe" ;;
        bld/rc/rc/binbuild)     targets="bwrc.exe" ;;
        bld/cg/binbuild)        targets="cg.lib" ;;
        bld/cc/i86/binbuild)    targets="bwcc.exe" ;;
        bld/cc/386/binbuild)    targets="bwcc386.exe" ;;
        bld/cc/axp/binbuild)    targets="bwccaxp.exe" ;;
        bld/cc/mps/binbuild)    targets="bwccmps.exe" ;;
        bld/cc/ppc/binbuild)    targets="bwccppc.exe" ;;
        bld/plusplus/i86/binbuild)  targets="bwpp.exe" ;;
        bld/plusplus/386/binbuild)  targets="bwpp386.exe" ;;
        bld/plusplus/axp/binbuild)  targets="bwppaxp.exe" ;;
        bld/wcl/owcc/binbuild)  targets="bowcc.exe" ;;
        bld/wcl/binbuild)       targets="bowcl.exe" ;;
        bld/dwarf/dw/binbuild)  targets="dwarfw.lib" ;;
        bld/plusplus/binbuild)  targets="bowpp.exe" ;;
        *)  targets=$(cd "$full" && ls *.map 2>/dev/null | sed 's/\.map$/.exe/' | sort -u) ;;
    esac
    if [ -z "$targets" ]; then
        targets=$(cd "$full" && ls *.exe 2>/dev/null || true)
    fi
    if [ -z "$targets" ]; then
        echo "SKIP $d (no targets)"; skip=$((skip+1)); continue
    fi
    echo "=== $d: targets: $(echo $targets | tr '\n' ' ')"
    for t in $targets; do
        log="$LOGDIR/$(echo $d | tr / _)__${t%.exe}.log"
        (
            cd "$full" || exit 42
            # Remove the stale (Linux x64) exe and object files so wmake
            # actually rebuilds; leaving the Linux exe makes wmake think
            # the target is up to date.
            rm -f "$t" *.obj *.o 2>/dev/null
            # cc/*/binbuild and plusplus/*/binbuild ship helper exes
            # (intlbin, mkcode, mkopcod1, mkopcode, mktrans, umktable,
            # icmask) that are Linux x64 and executed during the build.
            # They are not top-level targets, so purge them here too so
            # wmake regenerates them natively as part of bwcc/bwpp.
            case "$d" in bld/cc/*|bld/plusplus/*) rm -f intlbin.exe mkcode.exe mkopcod1.exe mkopcode.exe mktrans.exe umktable.exe icmask.exe 2>/dev/null ;; esac
            wmake -f ../binmake bootstrap=1 "$t"
        ) >"$log" 2>&1
        rc=$?
        if [ $rc -eq 0 ] && [ -f "$full/$t" ]; then
            kind=$(file -b "$full/$t" 2>/dev/null | head -c 40)
            echo "  PASS $t  [$kind]"
            # Install only .exe targets to build/binbuild/ (stripped of .exe).
            # .lib targets stay in place — the build chain references them
            # via relative paths (../../../bld/<x>/binbuild/<x>.lib).
            case "$t" in
                *.exe)
                    dest_name="${t%.exe}"
                    # Known rename: wstrip builds bwstripx.exe but installs as bwstrip
                    [ "$dest_name" = "bwstripx" ] && dest_name="bwstrip"
                    install -m 755 "$full/$t" "$OWROOT/build/binbuild/$dest_name"
                    ;;
            esac
            pass=$((pass+1))
        else
            echo "  FAIL $t  (rc=$rc, log $log)"
            FAILED+=("$d/$t")
            fail=$((fail+1))
        fi
    done
done

echo ""
echo "=========================================="
echo "pass=$pass fail=$fail skip=$skip"
if [ ${#FAILED[@]} -gt 0 ]; then
    echo "Failed targets:"
    for f in "${FAILED[@]}"; do echo "  $f"; done
fi
