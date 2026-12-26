#!/bin/sh
# Installs Blood for a workflow, in the version of workspace.blood.
set -eu
case $(uname -sm) in
    'Linux x86_64') for=linux-x86_64 sum=e17a873659d8efbc8b772a50fdfda5d4caa34918f03d69b7bbc519028aceda94 ;;
    'Linux aarch64') for=linux-arm64 sum=668b100fa33ad18a6ecd06977bf758c0c24eccdcdf2ea8f813d37d83c7f483d9 ;;
    'Darwin arm64') for=macos-arm64 sum=092cfc0b1a1b47b59e237d0ccf419a0c39ccc57e2f88b348fea947490574fac7 ;;
esac
version=0.0.24
grep -q "toolchain: \"$version\"" workspace.blood
mkdir "$RUNNER_TEMP/blood"
cd "$RUNNER_TEMP/blood"
curl -fsSL --retry 3 -o blood.tar.gz "https://github.com/anomalyco/blood/releases/download/v$version/blood-$version-$for.tar.gz"
echo "$sum  blood.tar.gz" | shasum -a 256 -c
tar -xzf blood.tar.gz
rm blood.tar.gz
echo "$PWD" >> "$GITHUB_PATH"
