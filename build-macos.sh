#!/usr/bin/env bash
set -euo pipefail

target=${1:-all}
jobs=${2:-4}
case "$target" in
    all|tests|smoke|configure) ;;
    *) echo 'Usage: bash build-macos.sh [all|tests|smoke|configure] [jobs]' >&2; exit 2 ;;
esac
if [[ $# -gt 2 || ! $jobs =~ ^[1-9][0-9]*$ ]]; then
    echo 'Pass a positive job count as the second argument.' >&2
    exit 2
fi
if [[ $(uname -s) != Darwin ]]; then
    echo 'This script requires macOS.' >&2
    exit 1
fi
if ! command -v cmake >/dev/null || ! command -v ctest >/dev/null; then
    echo 'Install CMake 3.22 or later and add it to PATH.' >&2
    exit 1
fi

root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
build_dir="$root/build/macos"
juce_dir=${VERLINE_JUCE_DIR:-}
if [[ -z "$juce_dir" ]]; then
    juce_dir="$root/.tools/JUCE-8.0.6"
    if [[ ! -f "$juce_dir/CMakeLists.txt" ]]; then
        juce_dir="$root/../sightline/.tools/JUCE-8.0.6"
    fi
fi
if [[ "$target" != tests && ! -f "$juce_dir/CMakeLists.txt" ]]; then
    echo 'JUCE 8.0.6 is required for plug-in builds. See README.md or set VERLINE_JUCE_DIR.' >&2
    exit 1
fi

cmake -S "$root" -B "$build_dir" -DCMAKE_BUILD_TYPE=Release "-DVERLINE_JUCE_DIR=$juce_dir"
case "$target" in
    configure) ;;
    tests)
        cmake --build "$build_dir" --config Release --parallel "$jobs" --target VerlineTests
        ctest --test-dir "$build_dir" -C Release --output-on-failure -R '^VerlineDSP$'
        ;;
    smoke)
        cmake --build "$build_dir" --config Release --parallel "$jobs" --target VerlineSmoke
        ctest --test-dir "$build_dir" -C Release --output-on-failure -R '^VerlineSmoke$'
        ;;
    all)
        cmake --build "$build_dir" --config Release --parallel "$jobs"
        artifacts="$build_dir/Verline_artefacts/Release"
        au="$artifacts/AU/verline.component"
        if [[ ! -d "$au" ]]; then
            echo "The AU component was not built at $au" >&2
            exit 1
        fi
        mkdir -p "$root/dist"
        rm -rf "$root/dist/verline.component"
        # ditto keeps the bundle's resources and signature intact.
        ditto "$au" "$root/dist/verline.component"
        printf 'VST3: %s\nAU: %s\nStandalone: %s\nCopied AU: %s\n' \
            "$artifacts/VST3/verline.vst3" "$au" "$artifacts/Standalone/verline.app" "$root/dist/verline.component"
        echo 'Install the AU into ~/Library/Audio/Plug-Ins/Components to use it in Logic or GarageBand.'
        ;;
esac
