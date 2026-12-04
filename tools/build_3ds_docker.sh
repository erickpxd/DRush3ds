#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
docker_command=(docker)
if [[ ${1:-} == --sudo ]]; then
    docker_command=(sudo docker)
    shift
fi
app=diagnostic
if [[ ${1:-} == --runtime ]]; then
    app=runtime
    shift
fi
if (( $# != 0 )); then
    printf 'Uso: bash tools/build_3ds_docker.sh [--sudo] [--runtime]\n' >&2
    exit 2
fi

image=devkitpro/devkitarm@sha256:116afba8df8453961de2936ffab20dd441edf4d682856c1ec8b0e53d7ed0bbf5
"${docker_command[@]}" run --rm --user "$(id -u):$(id -g)" \
    --mount "type=bind,source=$PWD,target=/project" --workdir /project \
    "$image" bash -c '
        set -e
        export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM
        export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
        arm-none-eabi-gcc --version
        dkp-pacman -Q devkitARM libctru citro2d citro3d
        make PROFILE=release APP="$1"
        make PROFILE=debug APP="$1"
        if [[ "$1" == runtime ]]; then
            sha256sum build/runtime-{release,debug}/DiamondRush3DS-runtime.3dsx
        else
            sha256sum build/{release,debug}/DiamondRush3DS.3dsx
        fi
    ' build_3ds "$app"
