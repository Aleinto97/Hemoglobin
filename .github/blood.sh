#!/bin/sh
# Installs Blood for a workflow, in the version of workspace.blood.
set -eu
case $(uname -sm) in
    'Linux x86_64') for=linux-x86_64 sum=22bc7b4896607dfc0d69dab91db54416b94367b81646e77d12054f682866ec9a ;;
    'Linux aarch64') for=linux-arm64 sum=d91624e00ac7560d213b17b6e0e44bd147710971a15a4fbd6985bf6efb506d7e ;;
    'Darwin arm64') for=macos-arm64 sum=f211878a859e2c230a952092a10b07979783afc18d68ab321f4ea927c3e34355 ;;
esac
version=0.0.23
grep -q "toolchain: \"$version\"" workspace.blood
mkdir "$RUNNER_TEMP/blood"
cd "$RUNNER_TEMP/blood"
curl -fsSL --retry 3 -o blood.tar.gz "https://github.com/anomalyco/blood/releases/download/v$version/blood-$version-$for.tar.gz"
echo "$sum  blood.tar.gz" | shasum -a 256 -c
tar -xzf blood.tar.gz
rm blood.tar.gz
echo "$PWD" >> "$GITHUB_PATH"
