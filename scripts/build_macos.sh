#!/bin/bash
# Builds Swarana (Tanpura) as AU + VST3 + Standalone, universal (Apple silicon + Intel), and installs to the user plugin folders.
# Needs: Xcode command line tools, cmake (brew install cmake). First run downloads JUCE 8.0.4.
set -e
cd "$(dirname "$0")/.."
cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Tanpura_AU Tanpura_VST3 Tanpura_Standalone -j8
echo "Done. AU -> ~/Library/Audio/Plug-Ins/Components, VST3 -> ~/Library/Audio/Plug-Ins/VST3 (copied after build)."
echo "If Logic does not see it: killall -9 AudioComponentRegistrar; auval -v aumu Tanp Sanj"
