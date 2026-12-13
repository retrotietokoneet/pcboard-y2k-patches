#!/usr/bin/env bash
# Layer the opt-in DOS user sidecars on a completed guarded Y2K or H32 build.
# ZIP-free: the project's own files come from src/, not a recovery ZIP.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if (( $# != 1 )); then
    echo "Usage: bash scripts/build-experimental-users.sh GUARDED_RUN" >&2
    exit 2
fi

base="$(realpath -e -- "$1")"
output_root="${PCBOARD_BUILD_ROOT:-$root/.work}"
app="${PCBOARD_DOSBOX:-$root/.work/tools/DOSBox-X-2026.10.01-anylinux-x86_64.AppImage}"
app="$(realpath -e -- "$app")"
base_main="$base/c/FULL/PCBSRCV/014/MAIN"
base_response=Y2KLINK.RES
if [[ -f "$base_main/H32LINK.RES" ]]; then
    base_response=H32LINK.RES
    if ! cmp -s "$base/h32-tools/RESULT.OUT" <(printf 'OK\r\n'); then
        echo "Use a completed H32 build with its maintenance tools." >&2
        exit 1
    fi
fi
if [[ ! -x "$app" || ! -f "$base_main/$base_response" ]] ||
   ! cmp -s "$base/link/RESULT.OUT" <(printf 'OK\r\n'); then
    echo "Use a completed guarded Y2K or H32 source build and an executable DOSBox-X." >&2
    exit 1
fi

lock_modules=(PCBLKIO PCBLOCK)
shared_headers=(PCBDSIO "${lock_modules[@]}")
src_headers=(USRID "${shared_headers[@]}")
if [[ $base_response == Y2KLINK.RES ]]; then
    :
fi
if [[ $base_response == H32LINK.RES ]]; then
    for header in "${shared_headers[@]}"; do
        if ! cmp -s "$root/src/$header.H" "$base_main/SOURCE/H/$header.H"; then
            printf 'Project header src/%s.H differs from the H32 build in %s\n' "$header" "$base" >&2
            exit 1
        fi
    done
    src_headers=(USRID)
fi
python3 "$root/scripts/audit-source-build.py" --verify "$base" "$base_response"

mkdir -p "$output_root"
run="$(mktemp -d "$(realpath -- "$output_root")/experimental-users-XXXXXX")"
printf 'Run directory: %s\n' "$run"
source "$root/scripts/build-dosbox.sh"
trap 'rm -rf -- "$run/dosbox"' EXIT
app="$(prepare_build_dosbox "$app" "$run")"
cp -a "$base/c" "$run/"
main="$run/c/FULL/PCBSRCV/014/MAIN"
tools="$run/c/UIDTOOLS"
mkdir "$tools"
if [[ $base_response == H32LINK.RES ]]; then
    cp -a "$base/h32-tools" "$run/"
fi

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

batch() {
    local file="$1"
    shift
    printf '%s\r\n' '@echo off' "$@" 'if errorlevel 1 goto fail' \
        'echo OK>D:\RESULT.OUT' 'goto end' ':fail' 'echo FAIL>D:\RESULT.OUT' ':end' > "$file"
}

for module in USRLAST USRDOS USRLIFE USRKEY USRSTAMP; do
    cp "$root/src/$module.C" "$main/SOURCE/MAIN/"
    cp "$root/src/$module.H" "$main/SOURCE/H/"
done
for header in "${src_headers[@]}"; do
    cp "$root/src/$header.H" "$main/SOURCE/H/$header.H"
done
cp "$root/src/USRID.C" "$main/SOURCE/MAIN/USRID.C"
user_modules=(USRLAST USRDOS USRLIFE USRKEY USRSTAMP USRID)
if [[ $base_response == Y2KLINK.RES ]]; then
    for module in "${lock_modules[@]}"; do
        cp "$root/src/$module.C" "$main/SOURCE/MAIN/$module.C"
    done
    user_modules+=("${lock_modules[@]}")
fi

if ! grep -Fq 'putuserrecordchecked(CHECKDIRTY)' "$main/SOURCE/MAIN/RECYCLE.C"; then
    python3 "$root/scripts/apply-checked-user-save.py" "$main"
fi
python3 "$root/scripts/apply-experimental-last-on.py" \
    "$main/SOURCE/MAIN/RECYCLE.C" "$main/SOURCE/NODE/LOGIN.C" "$main/SOURCE/USERS/USERSTAT.C"
python3 "$root/scripts/apply-experimental-uid-creation.py" "$main/SOURCE/USERS/USERS.C"
python3 "$root/scripts/apply-offline-user-maintenance.py" "$main/SOURCE/MAIN/SHELL.C"
python3 "$root/scripts/apply-experimental-user-delete.py" "$main"
python3 "$root/scripts/apply-experimental-ppl-alt-user.py" "$main"
python3 "$root/scripts/apply-experimental-sysop-user-edit.py" "$main"
python3 "$root/scripts/apply-experimental-fresh-login.py" "$main"

printf '%s\r\n' 'SOURCE\MAIN\INIT.C' 'SOURCE\MAIN\SYS.C' 'SOURCE\MAIN\RECYCLE.C' \
    'SOURCE\MAIN\SHELL.C' 'SOURCE\NODE\LOGIN.C' 'SOURCE\USERS\USERS.C' \
    'SOURCE\USERS\USRMAINT.C' 'SOURCE\USERS\USERSTAT.C' 'SOURCE\PPL\SCREXEC.CPP' \
    'SOURCE\MAIN\USRLAST.C' 'SOURCE\MAIN\USRDOS.C' 'SOURCE\MAIN\USRLIFE.C' \
    'SOURCE\MAIN\USRKEY.C' 'SOURCE\MAIN\USRSTAMP.C' 'SOURCE\MAIN\USRID.C' > "$main/USERBBS.RES"
if [[ $base_response == Y2KLINK.RES ]]; then
    printf 'SOURCE\\MAIN\\%s.C\r\n' "${lock_modules[@]}" >> "$main/USERBBS.RES"
fi
{
    for module in "${user_modules[@]}"; do
        printf '/o- OBJ\\BC31\\%s.OBJ+\r\n' "$module"
    done
    cat "$main/$base_response"
} > "$main/USRLINK.RES"

batch "$main/USERBBS.BAT" \
    'bcc +153\PCBOARD.CFG -D___EXEC___ -DPCB_NODE_LASTON -DPCB_UID_CREATE @COPT.RES @INPUT.RES @USERBBS.RES > D:\BUILD.LOG'
batch "$main/USRLINK.BAT" \
    'date 01/01/2000' 'time 12:00:00' 'date > D:\CLOCK.TXT' \
    'tlink /c /m /P OBJ\BC31\C0L @USRLINK.RES,D:\PCBOARD,D:\PCBOARD,@153\LIBSBC31.RES > D:\LINK.LOG'
dos compile 105 '\FULL\PCBSRCV\014\MAIN' 'call USERBBS.BAT'
dos link 45 '\FULL\PCBSRCV\014\MAIN' 'call USRLINK.BAT'
python3 "$root/scripts/audit-source-build.py" "$run" USRLINK.RES

cp "$root/src/USRREC.C" "$root/tests/dos/USRLAUN.C" "$tools/"
cp "$main/SOURCE/MAIN/"{USRKEY,USRDOS,USRSTAMP,USRLIFE,PCBDATE,USRID}.C "$tools/"
cp "$main/SOURCE/H/"{USRKEY,USRDOS,USRSTAMP,USRLIFE,PCBDATE,USRID,PCBDSIO,PCBLKIO,PCBLOCK}.H "$tools/"
for module in "${lock_modules[@]}"; do
    cp "$main/OBJ/BC31/$module.OBJ" "$tools/"
done
printf '%s\r\n' '-P -ml -IC:\BC31\INCLUDE -LC:\BC31\LIB -eD:\USRREC.EXE' \
    'USRREC.C USRKEY.C USRDOS.C USRSTAMP.C USRLIFE.C PCBDATE.C USRID.C PCBLKIO.OBJ PCBLOCK.OBJ' > "$tools/USRREC.RES"
printf '%s\r\n' '-P -ms -DPCB_NODE_LASTON -IC:\BC31\INCLUDE -LC:\BC31\LIB -eD:\USRLAUN.EXE' \
    'USRLAUN.C USRLIFE.C' > "$tools/USRLAUN.RES"
batch "$tools/UIDTOOLS.BAT" 'bcc @USRREC.RES > D:\USRREC.LOG' 'if errorlevel 1 goto fail' \
    'bcc @USRLAUN.RES > D:\USRLAUN.LOG'
dos tools 45 '\UIDTOOLS' 'call UIDTOOLS.BAT'
PYTHONPATH="$root/scripts" python3 -c \
    'from dos_mz import validate_exe; from pathlib import Path; import sys
for path in sys.argv[1:]:
    validate_exe(Path(path))' "$run/tools/USRREC.EXE" "$run/tools/USRLAUN.EXE"
sha256sum "$run/tools/USRREC.EXE" "$run/tools/USRLAUN.EXE"
