#!/usr/bin/env bash
# Builds Anthropic's Rattle compiler on x86-64 Linux, such as Ubuntu in WSL2 on Windows,
# so the Rattle port in ../rattle can be compiled and its proofs checked.
#
# Run it from your Linux home folder, not from a Windows drive under /mnt (much slower in WSL):
#   bash ~/rattle-work/swmm5-xsect-rattle/tools/build_rattle_wsl.sh
# The bootstrap takes about 4 to 6 hours on 12 cores, and can be silent for an hour.
# Keep the Ubuntu window open, the PC plugged in, and sleep turned off until it finishes.
set -euo pipefail

WORK=${WORK:-$HOME/rattle-work}

[ "$(uname -m)" = x86_64 ] || { echo "Rattle needs x86-64 Linux."; exit 1; }
case "$WORK" in /mnt/*) echo "Put WORK in your Linux home, not on a Windows drive."; exit 1;; esac

mem_gb=$(awk '/MemTotal/{print int($2/1048576)}' /proc/meminfo)
swap_gb=$(awk '/SwapTotal/{print int($2/1048576)}' /proc/meminfo)
echo "Linux sees $(nproc) threads, ${mem_gb} GB of memory and ${swap_gb} GB of swap."
if [ $((mem_gb + swap_gb)) -lt 40 ]; then
  echo "That is under 40 GB of memory plus swap. Rattle asks for 32 GiB of memory."
  echo "On Windows, set memory and swap in %UserProfile%\\.wslconfig and run 'wsl --shutdown' first."
  read -r -p "Carry on anyway? [y/N] " ok; [ "$ok" = y ] || exit 1
fi

echo "== Packages"
sudo apt-get update
sudo apt-get install -y build-essential git curl ca-certificates python3 pkg-config

echo "== Rust"
if ! command -v rustup >/dev/null; then
  curl --proto '=https' --tlsv1.2 -sSf https://sh.rustup.rs | sh -s -- -y --default-toolchain stable
fi
. "$HOME/.cargo/env"

echo "== Bazel (bazelisk), for building the swmm_xsect crate after the bootstrap"
mkdir -p "$HOME/.local/bin"
if ! command -v bazel >/dev/null && [ ! -x "$HOME/.local/bin/bazel" ]; then
  curl -fsSL -o "$HOME/.local/bin/bazel" https://github.com/bazelbuild/bazelisk/releases/latest/download/bazelisk-linux-amd64
  chmod +x "$HOME/.local/bin/bazel"
fi

echo "== Sources"
mkdir -p "$WORK"; cd "$WORK"
[ -d rattle ] || git clone --depth 1 https://github.com/anthropics/rattle
[ -d swmm5-xsect-rattle ] || git clone --depth 1 https://github.com/SWMMBobSWMM6/swmm5-xsect-rattle
( cd rattle && git log -1 --format='Rattle commit %h, %cd' )

echo "== Toolchain pinned by rattle/antt/rust-toolchain.toml, and the musl target"
cd rattle/antt
rustup toolchain install 2>/dev/null || rustup show
rustup target add x86_64-unknown-linux-musl

echo "== Bootstrap, started $(date)"
echo "   The log is $WORK/bootstrap.log. A healthy run can print nothing for an hour."
cd ../rattle
./bootstrap.sh 2>&1 | tee "$WORK/bootstrap.log"
echo "== Finished $(date). The compiler is $WORK/rattle/rattle/build/rattle"
