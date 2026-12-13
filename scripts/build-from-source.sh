#!/usr/bin/env bash
# Build the local PCBoard 15.3 Y2K candidate from the released v0.014 source
# and the project's own files. ZIP-free: the six upstream-derived changes come
# from patches/ (applied in place and verified by SHA-256) and the project's
# own files come from src/. No PCBD157U.ZIP is required.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cache="${PCBOARD_CACHE:-$root/.cache/pcboard}"
source_zip="$cache/pcboard15.3sourcev0.014.zip"
app="${PCBOARD_DOSBOX:-$root/.work/tools/DOSBox-X-2026.10.01-anylinux-x86_64.AppImage}"

history32=false
if [[ ${1:-} == --event-h32 ]]; then
    history32=true
    shift
fi
if (( $# > 0 )); then
    echo "Usage: bash scripts/build-from-source.sh [--event-h32]" >&2
    exit 2
fi

# Project-owned files live in src/ (flat). Upstream-derived changes live in
# patches/ and are applied by scripts/apply-patches.sh onto the extracted tree.
ppl_sources=(EVALP.CPP NEWSCR.CPP VAR.CPP)
event_helpers=(EVTMIN EVTJD EVTRECUR)
history_modules=()
h32_tool_sources=(H32INIT.C H32MIG.C H32CHK.C H32REC.C HISTINIT.C HISTINIT.H)
if [[ $history32 == true ]]; then
    history_modules=(EVTHIST PCBDOSIO PCBDSIO PCBLKIO PCBLOCK)
fi

if [[ ! -x "$app" || ! -f "$root/.work/BC31/BIN/BCC.EXE" || ! -f "$source_zip" ]]; then
    echo "Run bash scripts/setup.sh first with the same PCBOARD_CACHE." >&2
    exit 1
fi
printf '%s  %s\n' ac0b182470e8862c31aa3a17131ef5dc224c05948b808cc187059abb3513ca8f \
    "$source_zip" | sha256sum --check --status

run="$(mktemp -d "$root/.work/source-XXXXXX")"
printf 'Run directory: %s\n' "$run"
source "$root/scripts/build-dosbox.sh"
trap 'rm -rf -- "$run/dosbox"' EXIT
app="$(prepare_build_dosbox "$app" "$run")"
mkdir -p "$run/c/FULL"
unzip -q "$source_zip" 'PCBSRCV/014/*' 'LIB/*' -d "$run/c/FULL"
# The DTFIX DATESTR patch derives from the 000 tree, not 014; extract it so
# apply-patches.sh has the exact base it verifies against.
unzip -q "$source_zip" 'PCBSRCV/000/LIB/SOURCE/SCREEN/DATESTR.C' -d "$run/c/FULL"
cp -a "$root/.work/BC31" "$run/c/"
main="$run/c/FULL/PCBSRCV/014/MAIN"
lib="$run/c/FULL/PCBSRCV/014/LIB"

# Apply the six Y2K patches in place onto the extracted tree and verify each
# result by SHA-256. This replaces pulling the patched files out of the recovery
# ZIP.
bash "$root/scripts/apply-patches.sh" "$run/c/FULL/PCBSRCV"

batch() {
    local file="$1"
    shift
    printf '%s\r\n' '@echo off' "$@" 'if errorlevel 1 goto fail' \
        'echo OK > D:\RESULT.OUT' 'goto end' ':fail' 'echo FAIL > D:\RESULT.OUT' ':end' > "$file"
}

dos() {
    local stage="$1" seconds="$2" directory="$3" command="$4"
    local out="$run/$stage"
    mkdir -p "$out/config" "$out/cache"
    SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        XDG_CONFIG_HOME="$out/config" XDG_CACHE_HOME="$out/cache" \
        "$app" -defaultconf -time-limit "$seconds" \
        -set 'cpu core=normal' -set 'cpu cputype=386' -set 'cpu cycles=20000' \
        -c "mount c \"$run/c\"" -c "mount d \"$out\"" -c 'c:' -c 'set PATH=C:\BC31\BIN' \
        -c "cd $directory" -c "$command" -c exit < /dev/null > "$out/emulator.log" 2>&1
    if ! cmp -s "$out/RESULT.OUT" <(printf 'OK\r\n'); then
        printf '%s failed. See %s\n' "$stage" "$out" >&2
        return 1
    fi
}

sed -i 's@^-I.*@-IC:\\BC31\\INCLUDE;..\\..\\H\r@; s@^-L.*@-LC:\\BC31\\LIB\r@' "$lib/CFG/BC31/PCBOARD.CFG"
mkdir -p "$main/OBJ/BC31"
batch "$run/c/LIB.BAT" 'make -fMAKEFILE > D:\BUILD.LOG'
flags='-DNUMNODES=PCB_MAXNODES=2 -DNODES=2 -DMP -DCOMM -DFIDO -DSTATS -DDBASE'
printf '%s\r\n' '@echo off' 'set BC31PATH=C:\BC31' 'call BCDOS.BAT' 'set LIBSDIR=C:\FULL\LIB' > "$main/ENV.BAT"
batch "$main/STEP1.BAT" 'call ENV.BAT' "make -f153\PCBOARD.MAK $flags 153\PCBOARD.CFG step1.\$\$\$ > D:\BUILD.LOG"
batch "$main/STEP2.BAT" 'call ENV.BAT' 'if exist BCC.RES del BCC.RES' \
    "make -f153\PCBOARD.MAK $flags 153\LIBSBC31.RES step2.\$\$\$ > D:\BUILD.LOG"

response='153\PCB_BC31.RES'
# Y2K candidate: the six patches are already applied in place by apply-patches.sh.
# Copy the project's own files from src/ into the build tree.
for source in "${ppl_sources[@]}"; do
    cp "$root/src/$source" "$main/SOURCE/PPL/$source"
done
cp "$root/src/VAR.HPP" "$main/SOURCE/H/VAR.HPP"
for module in EVENT "${event_helpers[@]}"; do
    cp "$root/src/$module.C" "$main/SOURCE/MAIN/$module.C"
done
for module in "${event_helpers[@]}"; do
    cp "$root/src/$module.H" "$main/SOURCE/H/$module.H"
done
cp "$root/src/"{PCBDATE,PPLD32}.C "$main/SOURCE/MAIN/"
cp "$root/src/"{PCBDATE,PPLD32}.H "$main/SOURCE/H/"
python3 "$root/scripts/apply-user-date-policy.py" "$main"
python3 "$root/scripts/apply-checked-user-save.py" "$main"
python3 "$root/scripts/apply-login-admission.py" "$main/SOURCE/NODE"
python3 "$root/scripts/apply-event-layout-check.py" "$main/SOURCE/MAIN/EVENT.C"
python3 "$root/scripts/apply-event-slot-lock.py" "$main/SOURCE/MAIN/EVENT.C"
# The patched 000/DATESTR.C is the Y2K DATESTR source; place it for the build.
cp "$run/c/FULL/PCBSRCV/000/LIB/SOURCE/SCREEN/DATESTR.C" "$main/DATESTR.C"
printf '%s\r\n' '-c -P -K -ml -3 -IC:\BC31\INCLUDE;..\LIB\H -DPCBOARD -DCPU386 -DNDEBUG -nOBJ\BC31 DATESTR.C' > "$main/DATESTR.RES"
{
    printf '%s\r\n' 'SOURCE\MAIN\PCBDATE.C' 'SOURCE\MAIN\PPLD32.C' \
        'SOURCE\MAIN\EVTMIN.C' 'SOURCE\MAIN\EVTJD.C' 'SOURCE\MAIN\EVTRECUR.C'
} > "$main/Y2KBUILD.RES"
batch "$main/Y2KBUILD.BAT" 'bcc @DATESTR.RES > D:\DATESTR.LOG' 'if errorlevel 1 goto fail' \
    'bcc +153\PCBOARD.CFG -D___EXEC___ @COPT.RES @INPUT.RES @Y2KBUILD.RES > D:\BUILD.LOG'
response='Y2KLINK.RES'
if [[ $history32 == true ]]; then
    for module in "${history_modules[@]}"; do
        cp "$root/src/$module.C" "$main/SOURCE/MAIN/$module.C"
        cp "$root/src/$module.H" "$main/SOURCE/H/$module.H"
    done
    {
        printf '%s\r\n' '-DPCB_HIST32' 'SOURCE\MAIN\EVENT.C'
        printf 'SOURCE\\MAIN\\%s.C\r\n' "${history_modules[@]}"
    } > "$main/H32MODE.RES"
    batch "$main/H32MODE.BAT" \
        'bcc +153\PCBOARD.CFG -D___EXEC___ @COPT.RES @INPUT.RES @H32MODE.RES > D:\BUILD.LOG'
    response='H32LINK.RES'

    h32_tools="$run/c/H32TOOLS"
    mkdir "$h32_tools"
    for source in "${h32_tool_sources[@]}"; do
        cp "$root/src/$source" "$h32_tools/$source"
    done
    cp "$main/SOURCE/MAIN/PCBDATE.C" "$main/SOURCE/H/PCBDATE.H" "$h32_tools/"
    for tool in H32INIT H32MIG H32CHK H32REC; do
        printf '%s%s.EXE\r\n%s.C\r\n' \
            '-P -ml -IC:\BC31\INCLUDE -LC:\BC31\LIB -eD:\' "$tool" "$tool" > "$h32_tools/$tool.RES"
    done
    printf 'HISTINIT.C\r\n' >> "$h32_tools/H32INIT.RES"
    printf 'PCBDATE.C\r\n' >> "$h32_tools/H32REC.RES"
    batch "$h32_tools/BUILD.BAT" \
        'bcc @H32INIT.RES > D:\H32INIT.LOG' 'if errorlevel 1 goto fail' \
        'bcc @H32MIG.RES > D:\H32MIG.LOG' 'if errorlevel 1 goto fail' \
        'bcc @H32CHK.RES > D:\H32CHK.LOG' 'if errorlevel 1 goto fail' \
        'bcc @H32REC.RES > D:\H32REC.LOG'
fi
{
    for module in "${history_modules[@]}" EVTMIN EVTJD EVTRECUR DATESTR PPLD32 PCBDATE; do
        printf '/o- OBJ\\BC31\\%s.OBJ+\r\n' "$module"
    done
    cat "$main/153/PCB_BC31.RES"
} > "$main/$response"
batch "$main/LINK.BAT" \
    'date 01/01/2000' 'time 12:00:00' 'date > D:\CLOCK.TXT' \
    "tlink /c /m /P OBJ\BC31\C0L @$response,D:\PCBOARD,D:\PCBOARD,@153\LIBSBC31.RES > D:\LINK.LOG"

dos_main='\FULL\PCBSRCV\014\MAIN'
jobs=()
for module in COUNTRY DOS DOSCLS MISC PCB SCREEN SYSTEM; do
    mkdir -p "$lib/BCDOS/BC31/$module/LARGE.386"
    dos "lib-$module" 180 '\FULL\PCBSRCV\014\LIB\SOURCE\'"$module" 'call C:\LIB.BAT' &
    jobs+=("$!")
done
dos main1 300 "$dos_main" 'call STEP1.BAT' &
jobs+=("$!")
failed=0
for job in "${jobs[@]}"; do
    wait "$job" || failed=1
done
if (( failed )); then exit 1; fi
dos main2 300 "$dos_main" 'call STEP2.BAT'
dos y2k 60 "$dos_main" 'call Y2KBUILD.BAT'
if [[ $history32 == true ]]; then dos event-h32 60 "$dos_main" 'call H32MODE.BAT'; fi
dos link 40 "$dos_main" 'call LINK.BAT'
if [[ $history32 == true ]]; then dos h32-tools 45 '\H32TOOLS' 'call BUILD.BAT'; fi
python3 "$root/scripts/audit-source-build.py" "$run" "$response"
