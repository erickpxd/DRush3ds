#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
project_dir="$PWD"
source_dir="$project_dir/private/SquirrelJME"
build_dir="$project_dir/private/nanocoat-host"
game="$project_dir/DiamondRush_Nokia_N95_EN_IGP_102.jar"

if [[ ! -f "$source_dir/nanocoat/CMakeLists.txt" || ! -r "$game" ]]; then
    printf 'Falta o checkout private/SquirrelJME ou o JAR local da edição 1.0.2.\n' >&2
    exit 1
fi
for command in cmake ninja cc git; do
    if ! command -v "$command" >/dev/null; then
        printf 'Dependência ausente: %s\n' "$command" >&2
        exit 1
    fi
done

export JAVA_HOME="${SQUIRRELJME_JAVA_HOME:-/usr/lib/jvm/java-11-openjdk-amd64}"
if [[ ! -x "$JAVA_HOME/bin/java" || ! -x "$JAVA_HOME/bin/javac" ]]; then
    printf 'Defina SQUIRRELJME_JAVA_HOME com o caminho de um JDK compatível.\n' >&2
    exit 1
fi
export PATH="$JAVA_HOME/bin:$PATH"
export GRADLE_USER_HOME="$build_dir/gradle-cache"
git -C "$source_dir" rev-parse HEAD
java -version

cmake -G Ninja -S "$source_dir/nanocoat" -B "$build_dir/native" \
    -DCMAKE_BUILD_TYPE=Release \
    -DSQUIRRELJME_ENABLE_FRONTEND_LIBJVM=ON \
    -DSQUIRRELJME_ENABLE_TESTING=OFF
cmake --build "$build_dir/native" --target SquirrelJME --parallel 2

cmake -G Ninja -S "$source_dir" -B "$build_dir/runtime"
cmake --build "$build_dir/runtime" --target romRelease --parallel 1
shopt -s nullglob
roms=("$build_dir/runtime"/squirreljme-*-fast.jar)
if (( ${#roms[@]} != 1 )); then
    printf 'Esperava um único JAR otimizado no diretório runtime.\n' >&2
    exit 1
fi

mkdir -p "$build_dir/run"
cd "$build_dir/run"
exec "$build_dir/native/bin/squirreljme" "-Xrom:${roms[0]}" -jar "$game"
