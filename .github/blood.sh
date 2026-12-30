#!/bin/sh
# Installs Blood for a workflow, in the version of workspace.blood.
set -eu
kind=tar.gz sums='shasum -a 256'
case $(uname -sm) in
    'Linux x86_64') for=linux-x86_64 sum=6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b ;;
    'Linux aarch64') for=linux-arm64 sum=657610f36a2c0b04148a651f2f1308f58ef304e11f2991a4b7e0ad2207db1bce ;;
    'Darwin arm64') for=macos-arm64 sum=67037f4b13d6e8eacfd9f320dac2a02f9f6fe393263bed06d02ba281db2d9ee1 ;;
    MINGW*x86_64) for=windows-x86_64 sum=096ab95093b94792736121437f43f5eed7a240d14030196c126db79dd1f6aa0b kind=zip sums=sha256sum ;;
esac
version=0.0.28
grep -q "toolchain: \"$version\"" workspace.blood
mkdir "$RUNNER_TEMP/blood"
cd "$RUNNER_TEMP/blood"
curl -fsSL --retry 3 -o "blood.$kind" "https://github.com/anomalyco/blood/releases/download/v$version/blood-$version-$for.$kind"
echo "$sum  blood.$kind" | $sums -c
case $kind in
    zip) "$SYSTEMROOT/System32/tar.exe" -xf blood.zip && cygpath -w "$PWD/bin" >> "$GITHUB_PATH" ;;
    *) tar -xzf blood.tar.gz && echo "$PWD" >> "$GITHUB_PATH" ;;
esac
rm "blood.$kind"
