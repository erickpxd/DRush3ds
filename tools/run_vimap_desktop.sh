#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
project_dir="$PWD"
game="$project_dir/Diamond Rush (2013)(ViMAP)(v2.0.0)( DIAMOND Dopod S1)(a).jar"
game_sha=510b1438a3903b5cce8c16d16bb961ec523b58203cb41ab5265ec4cab4ac26bb
runtime_sha=27eb4f51d4201b6f7682ed0259d08d86e0410d41f572412812fe1ae928df9688
runtime_url=https://github.com/TASEmulators/freej2me-plus/releases/download/1.52/freej2me-v1.52.zip

for command in curl sha256sum unzip java; do
    command -v "$command" >/dev/null || {
        printf 'Comando necessário: %s\n' "$command" >&2
        exit 1
    }
done
printf '%s  %s\n' "$game_sha" "$game" | sha256sum --check --status || {
    printf 'JAR ViMAP (a) ausente ou diferente do arquivo inspecionado.\n' >&2
    exit 1
}

mkdir -p -- "$project_dir/private"
run_dir=$(mktemp -d -- "$project_dir/private/vimap-desktop.XXXXXX")
cd -- "$run_dir"
printf 'Arquivos do teste: %s\n' "$run_dir"
curl --fail --location --connect-timeout 10 --max-time 120 \
    --output freej2me.zip "$runtime_url"
printf '%s  %s\n' "$runtime_sha" freej2me.zip | sha256sum --check
unzip -q freej2me.zip
mapfile -d '' -t runtime_jars < <(find . -type f -iname freej2me.jar -print0)
if (( ${#runtime_jars[@]} != 1 )); then
    printf 'Esperava um único freej2me.jar na distribuição oficial.\n' >&2
    exit 1
fi

exec java -jar "${runtime_jars[0]}" "$game"
