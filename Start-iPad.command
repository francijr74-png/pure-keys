#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
root="$PWD"
if [[ "$(uname -s)" != Darwin || "$(sysctl -n hw.optional.arm64 2>/dev/null || echo 0)" != 1 ]]; then
    echo "Use an Apple Silicon Mac with Xcode and an iOS Simulator runtime."
    exit 1
fi
if [[ -d /Applications/Xcode.app/Contents/Developer && -z "${DEVELOPER_DIR:-}" ]]; then
    export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
fi
if ! xcrun --sdk iphoneos --show-sdk-path >/dev/null 2>&1; then
    echo "Install full Xcode and open it once to finish setup."
    exit 1
fi
if [[ "${1:-}" != device ]]; then
    udid=$(xcrun simctl list devices available -j | xcrun python3 -c '
import json,sys
choices=[]
for runtime,devices in json.load(sys.stdin)["devices"].items():
    if ".iOS-" not in runtime: continue
    version=tuple(map(int,runtime.split(".iOS-")[1].split("-")))
    if version[0]<16: continue
    for d in devices:
        if "iPad" in d.get("deviceTypeIdentifier",d["name"]):
            choices.append((d["state"]=="Booted",version,d["udid"]))
print(max(choices)[2] if choices else "")')
    if [[ -z "$udid" ]]; then
        echo "In Xcode install an iOS 16 or later simulator runtime and create an iPad simulator."
        exit 1
    fi
fi
exec > >(tee "$root/Build.log") 2>&1
export CMAKE_BUILD_PARALLEL_LEVEL=2
mkdir -p tools
cmake_bin="$root/tools/cmake-3.31.6-macos-universal/CMake.app/Contents/bin"
if [[ ! -x "$cmake_bin/cmake" ]]; then
    echo "Fetching CMake 3.31.6 for this folder only..."
    curl -fL --retry 3 https://github.com/Kitware/CMake/releases/download/v3.31.6/cmake-3.31.6-macos-universal.tar.gz -o tools/cmake.tar.gz
    echo "330b9514f5112e5ed4fb08b8b05803b776fd9b539a6ae12927d14dcc0ee2ba8d  tools/cmake.tar.gz" | shasum -a 256 -c -
    tar xzf tools/cmake.tar.gz -C tools
fi
export PATH="$cmake_bin:$PATH"
if [[ ! -d tools/JUCE ]]; then
    git clone --depth 1 --branch 8.0.6 https://github.com/juce-framework/JUCE.git tools/JUCE
fi
[[ "$(git -C tools/JUCE rev-parse HEAD)" == 51a8a6d7aeae7326956d747737ccf1575e61e209 ]] || { echo "Unexpected JUCE version"; exit 1; }
if [[ "${1:-}" == device ]]; then
    bash scripts/configure-ipad.sh -DFETCHCONTENT_SOURCE_DIR_JUCE="$root/tools/JUCE"
    open build-ipad/PureKeys.xcodeproj
    exit 0
fi
cmake -S . -B build-sim -G Xcode -DCMAKE_SYSTEM_NAME=iOS \
    -DCMAKE_OSX_SYSROOT=iphonesimulator -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 \
    -DCMAKE_OSX_ARCHITECTURES=arm64 -DFETCHCONTENT_SOURCE_DIR_JUCE="$root/tools/JUCE"
xcodebuild -project build-sim/PureKeys.xcodeproj -target PureKeys_Standalone \
    -configuration Release -sdk iphonesimulator -jobs 2 ARCHS=arm64 CODE_SIGNING_ALLOWED=NO build
app=$(find build-sim -type d -name 'Pure Keys.app' -print -quit)
[[ -n "$app" ]] || { echo "No simulator bundle found"; exit 1; }
bundle=$(/usr/libexec/PlistBuddy -c "Print :CFBundleIdentifier" "$app/Info.plist")
codesign --force --sign - "$app"
xcrun simctl bootstatus "$udid" -b
open -a Simulator --args -CurrentDeviceUDID "$udid"
xcrun simctl install "$udid" "$app"
docs="$(xcrun simctl get_app_container "$udid" "$bundle" data)/Documents"
mkdir -p "$docs"
for folder in Samples 'Pure Strings' 'Pure Upright'; do
    if [[ -d "$HOME/Music/Pure Keys/$folder" && ! -e "$docs/$folder" ]]; then
        cp -R "$HOME/Music/Pure Keys/$folder" "$docs/"
    fi
done
xcrun simctl launch --terminate-running-process "$udid" "$bundle"
