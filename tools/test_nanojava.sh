#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
project_dir="$PWD"
source_dir="$project_dir/private/Nano-Java"
game="$project_dir/DiamondRush_Nokia_N95_EN_IGP_102.jar"
java8="${NANOJAVA_JAVA_HOME:-/usr/lib/jvm/java-8-openjdk-amd64}"

mode=${1:-}
if (( $# > 1 )) || [[ -n "$mode" && $mode != --trace-draw && $mode != --test-layers ]]; then
    printf 'Uso: %s [--trace-draw|--test-layers]\n' "$0" >&2
    exit 2
fi

if [[ ! -r "$game" ]]; then
    printf 'JAR local 1.0.2 ausente.\n' >&2
    exit 1
fi
if [[ -n "$mode" ]]; then
    printf '%s  %s\n' '2e55649f88ff74f29b269ac4161e04dede4169f4371d1e32ad0f0e01d635fdd0' \
        "$game" | sha256sum --check --status || {
        printf 'O diagnóstico de camadas exige o JAR Nokia 1.0.2 testado neste projeto.\n' >&2
        exit 1
    }
fi
if [[ ! -x "$java8/bin/javac" || ! -x "$java8/bin/jar" ]]; then
    printf 'Instale openjdk-8-jdk ou defina NANOJAVA_JAVA_HOME para um JDK 8.\n' >&2
    exit 1
fi
export PATH="$java8/bin:$PATH"

mkdir -p "$project_dir/private"
if [[ ! -e "$source_dir" ]]; then
    git clone --depth 1 https://github.com/mostazaniikkkk/Nano-Java.git "$source_dir"
fi
git -C "$source_dir" rev-parse HEAD
make -C "$source_dir" -j2 classlib host
make -C "$source_dir" test

run_dir=$(mktemp -d -- "$project_dir/private/nanojava-test.XXXXXX")
printf 'Resultado privado: %s\n' "$run_dir"
cd "$run_dir"
mkdir rms
nanojava="$source_dir/build/host/nanojava"
if [[ -n "$mode" ]]; then
    nanojava="$run_dir/nanojava-trace"
    mapfile -d '' -t objects < <(find "$source_dir/build/host/obj" -name '*.o' -print0)
    trace_sources=("$project_dir/tools/trace_nanojava_draw.c")
    if [[ $mode == --test-layers ]]; then
        trace_sources=("$project_dir/tools/test_nanojava_layers.c"
                       "$project_dir/source/runtime/hud_layers.c" "$project_dir/source/portrait.c")
        export NANOJAVA_LAYER_JAR="$game"
    fi
    cc -std=c99 -O2 -Wall -Wextra -Werror -I "$source_dir/src" \
        -I "$project_dir/source" -I "$project_dir/source/runtime" \
        "${trace_sources[@]}" "${objects[@]}" -lm \
        -Wl,--wrap=native_register,--wrap=gfx_blit,--wrap=gfx_fill_rect,--wrap=pal_present \
        -o "$nanojava"
    export NANOJAVA_DRAW_TRACE="$run_dir/draw.tsv"
fi
# Try the same menu-to-game inputs used for the FreeJ2ME comparison.
keys='2500:-6,2650:-6:up,3500:-6,3650:-6:up,4500:-6,4650:-6:up'
keys+=',5500:-5,5650:-5:up,6500:-6,6650:-6:up,7500:-5,7650:-5:up'
keys+=',8500:-6,8650:-6:up,9500:-5,9650:-5:up,10500:-4,10650:-4:up'
keys+=',11500:-4,11650:-4:up,12500:-4,12650:-4:up,13500:-4,13650:-4:up'
run_ms=16000
if [[ $mode == --test-layers ]]; then
    keys+=',15500:-6,15650:-6:up'
    run_ms=17000
fi
NANOJAVA_STATS=1 timeout 35s "$nanojava" \
    --classlib "$source_dir/build/classlib.jar" --data rms --screen 240x320 \
    --run-ms "$run_ms" --keys "$keys" --screenshot frame.ppm --shot-every 1000 \
    --audio-out audio.wav "$game" 2>&1 | tee runtime.log
test -s frame.ppm
if [[ -n "$mode" ]]; then
    if [[ ! -s stage-layer.ppm || ! -s hud-layer.ppm ]]; then
        printf 'A execução não produziu o par de camadas validado. Confira draw.tsv e runtime.log.\n' >&2
        exit 1
    fi
fi
if [[ $mode == --test-layers ]]; then
    grep -Eq '^3DS atlas: [1-9][0-9]* full before, [1-9][0-9]* gameplay, [1-9][0-9]* dialogue, [0-9]+ world only, [1-9][0-9]* resumed, 0 full after, [1-9][0-9]* overlap pixels$' runtime.log
fi
