#!/bin/bash
# Build Maket and open it.
#   ./build.sh          build (Release) and launch
#   ./build.sh debug    build a Debug version and launch
#   ./build.sh xcode    generate an Xcode project in build-xcode/ and open it
#   ./build.sh tests    build and run the console test program (report in Measurements/)
#   ./build.sh bench 127.0.0.1:11434 model    put the helper's test requests to a language model (stage 18a)
#   ./build.sh examples 127.0.0.1:8000 model    let a model write scripts for your requests, to train on (stage 18b)
set -e
cd "$(dirname "$0")"
JOBS="$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)"

if [ "$1" = "xcode" ]; then
    cmake -B build-xcode -G Xcode
    open build-xcode/Maket.xcodeproj
    exit 0
fi

if [ "$1" = "tests" ] || [ "$1" = "bench" ] || [ "$1" = "examples" ]; then
    WHAT="$1"
    shift
    # Use the JUCE the app build already has, so that nothing is downloaded twice.
    JUCE_ARG=()
    if [ -d build/_deps/juce-src ]; then
        JUCE_ARG=("-DMAKET_JUCE_PATH=$(pwd)/build/_deps/juce-src")
    elif [ -f build/CMakeCache.txt ]; then
        JUCE_PATH="$(sed -n 's/^MAKET_JUCE_PATH:[A-Z]*=//p' build/CMakeCache.txt)"
        if [ -n "$JUCE_PATH" ]; then JUCE_ARG=("-DMAKET_JUCE_PATH=$JUCE_PATH"); fi
    fi
    # The same for Verovio (stage 11d).
    if [ -d build/_deps/verovio-src ]; then
        JUCE_ARG+=("-DMAKET_VEROVIO_PATH=$(pwd)/build/_deps/verovio-src")
    elif [ -f build/CMakeCache.txt ]; then
        VEROVIO_PATH="$(sed -n 's/^MAKET_VEROVIO_PATH:[A-Z]*=//p' build/CMakeCache.txt)"
        if [ -n "$VEROVIO_PATH" ]; then JUCE_ARG+=("-DMAKET_VEROVIO_PATH=$VEROVIO_PATH"); fi
    fi
    cmake -B build-tests -DCMAKE_BUILD_TYPE=Release -DMAKET_BUILD_TESTS=ON "${JUCE_ARG[@]}"
    cmake --build build-tests --config Release --target MaketTests -j "$JOBS"
    if [ "$WHAT" = "bench" ]; then
        exec ./build-tests/MaketTests_artefacts/Release/MaketTests --out Measurements --bench "$@"
    fi
    if [ "$WHAT" = "examples" ]; then
        exec ./build-tests/MaketTests_artefacts/Release/MaketTests --examples "$@"
    fi
    STATUS=0
    ./build-tests/MaketTests_artefacts/Release/MaketTests --out Measurements "$@" || STATUS=$?
    echo "Report: Measurements/report.md"
    exit $STATUS
fi

CONFIG=Release
[ "$1" = "debug" ] && CONFIG=Debug

cmake -B build -DCMAKE_BUILD_TYPE=$CONFIG
cmake --build build --config $CONFIG -j "$JOBS"

APP="build/Maket_artefacts/$CONFIG/Maket.app"
if [ -d "$APP" ]; then
    echo "Built: $APP"
    open "$APP"
fi
