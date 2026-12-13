#!/usr/bin/env bash
# Resolve the emulator, unpacking an AppImage into the build's scratch directory.
prepare_build_dosbox() {
    local executable run="$2"
    executable="$(realpath -e -- "$1")" || return 1
    if [[ "$executable" == *.AppImage ]]; then
        mkdir -- "$run/dosbox" || return 1
        if ! (cd "$run/dosbox" && env -u APPIMAGE_EXTRACT_AND_RUN "$executable" --appimage-extract) \
                > "$run/appimage-extract.log" 2>&1; then
            printf 'DOSBox-X extraction failed. See %s\n' "$run/appimage-extract.log" >&2
            return 1
        fi
        executable="$run/dosbox/squashfs-root/bin/dosbox-x"
    fi
    if [[ ! -x "$executable" ]]; then
        printf 'DOSBox-X executable unavailable at %s\n' "$executable" >&2
        return 1
    fi
    printf '%s\n' "$executable"
}
