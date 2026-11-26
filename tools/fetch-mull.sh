#!/bin/sh
# Downloads Mull 0.39.1's runner and its compiler plugin for LLVM 23, checks each asset against
# the SHA-256 written here, and unpacks both into the pixi environment's opt/mull, unless they are
# there.
set -eu

release=https://github.com/mull-project/mull/releases/download/0.39.1
mull=$CONDA_PREFIX/opt/mull
# The assets: the runner, and the compiler plugin for LLVM 23.
runner=Mull-0.39.1-macOS-aarch64-26.7.2.zip
plugin=Mull-23-0.39.1-LLVM-23.1.4-macOS-aarch64-26.7.2.zip
# Each asset's SHA-256 and name, as shasum checks them.
checksums="2ffeb4d0d91199c4c7588b26f018e70a057b2fd784f01421bcbdea0592106e3b  $runner
73521db507f6483b01cb72a263f7c3079164b34c77a771fbc873d87df7ba04bd  $plugin"

if [ "$(cat "$mull/checksums" 2> /dev/null)" = "$checksums" ]; then
    exit 0
fi
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
cd "$scratch"
for asset in "$runner" "$plugin"; do
    curl --fail --silent --show-error --location --output "$asset" "$release/$asset"
done
echo "$checksums" | shasum -a 256 --check --quiet
for asset in "$runner" "$plugin"; do
    unzip -q "$asset" -d mull
done
echo "$checksums" > mull/checksums
rm -rf "$mull"
mkdir -p "$(dirname "$mull")"
mv mull "$mull"
