#!/bin/bash
# Cirrus CI macOS lab build (arm64, Xcode 26.6): mirrors .github/workflows/macos-lab.yml
# for page_size=16k, ram=12gb, root_storage=true.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

export PATH="/opt/homebrew/bin:/opt/homebrew/sbin:$HOME/.cargo/bin:$PATH"
export HOMEBREW_NO_AUTO_UPDATE=1
export HOMEBREW_NO_INSTALL_CLEANUP=1
eval "$(/opt/homebrew/bin/brew shellenv)"

trap 'rc=$?; if [ "$rc" -ne 0 ]; then mkdir -p "$ROOT/artifacts/logs"; cp "$ROOT"/UniXNU/out/sheng/*/*/logs/*.log "$ROOT/artifacts/logs/" 2>/dev/null || true; fi' EXIT

PIN_UNIXNU=114d5fa7cfd0a8108a5c40e95dea0fd6c6aa1197
PIN_NATIVEMETAL=2ff51c48d99817a3ae586108388e8a3af4cd219b
PIN_UEFI=f8cd5789f33614fabee0901fbb512b050efbaa58
DEVICE_COMMIT="$(git rev-parse HEAD)"

echo "== brew install"
brew install python ninja cmake pkgconf dtc mtools bison glslang unifdef zstd openssl@3 llvm lld rustup

PY_PREFIX="$(brew --prefix python)"
export PATH="$PY_PREFIX/libexec/bin:$PY_PREFIX/bin:$PATH"
python3 --version

if ! command -v ipsw >/dev/null 2>&1; then
  IPSW_DIR="$ROOT/ipsw-bin"
  mkdir -p "$IPSW_DIR"
  IPSW_URL="https://github.com/blacktop/ipsw/releases/download/v3.1.764/ipsw_3.1.764_macOS_universal.tar.gz"
  curl -fsSL "$IPSW_URL" -o "$ROOT/ipsw.tar.gz"
  tar -xzf "$ROOT/ipsw.tar.gz" -C "$IPSW_DIR"
  IPSW_BIN="$(find "$IPSW_DIR" -type f -name ipsw | head -n 1)"
  chmod +x "$IPSW_BIN"
  export PATH="$(dirname "$IPSW_BIN"):$PATH"
fi
command -v ipsw

export PATH="$(brew --prefix rustup)/bin:$PATH"
command -v rustup

clone_pin() {
  local dir="$1" url="$2" commit="$3"
  rm -rf "$dir"
  git init -q "$dir"
  git -C "$dir" remote add origin "$url"
  git -C "$dir" fetch -q --depth 1 origin "$commit"
  git -C "$dir" checkout -q FETCH_HEAD
}

echo "== checkout sources"
clone_pin device https://github.com/Loewewe/sheng-dual.git "$DEVICE_COMMIT"
git -C device submodule update --init --recursive --depth 1 2>/dev/null || git -C device submodule update --init --recursive
git -C device/drivers/ShengNovatekTouch apply "$ROOT/patches/upstream/shengnovatek-pen-mode.patch"
git -C device/drivers/ShengHidInput apply "$ROOT/patches/upstream/shenghidinput-pen-ble.patch"
git -C device/drivers/QcaBluetooth apply "$ROOT/patches/upstream/qcabluetooth-stylus-adv-le-interval.patch"
if [ ! -d device/drivers/Ath12kWifi/deps/linux ]; then
  git clone -q --depth 1 --branch v7.0.14 --filter=blob:none --sparse https://github.com/gregkh/linux.git device/drivers/Ath12kWifi/deps/linux
fi
clone_pin UniXNU https://github.com/UniXNU/UniXNU.git "$PIN_UNIXNU"
git -C UniXNU submodule update --init --recursive --depth 1 2>/dev/null || git -C UniXNU submodule update --init --recursive
clone_pin NativeMetal https://github.com/UniXNU/NativeMetal.git "$PIN_NATIVEMETAL"
clone_pin uefi-sheng https://github.com/UniXNU/uefi-sheng.git "$PIN_UEFI"

echo "== UniXNU addon_tools hook and combined GopFramebuffer display branch"
git -C UniXNU apply "$ROOT/patches/upstream/unixnu-468-addon-tools.patch"
git -C UniXNU/drivers/AppleKeyStoreState apply "$ROOT/patches/upstream/applekeystore-nopass-unlocked.patch"
GOP_DIR="$ROOT/UniXNU/drivers/GopFramebuffer"
git -C "$GOP_DIR" fetch -q --depth 1 https://github.com/Loewewe/GopFramebuffer.git sheng-display-34-35-37
git -C "$GOP_DIR" diff HEAD FETCH_HEAD -- NativeLegacyDisplay.cpp | git -C "$GOP_DIR" apply
git -C "$GOP_DIR" apply "$ROOT/patches/upstream/gop-color-matrix.patch"
echo "8855fcdb415112c2df9df863908f6164675c000f7c567f33e7e41e30d1c4545e  $GOP_DIR/NativeLegacyDisplay.cpp" | shasum -a 256 -c -

echo "== dual-root patch"
python3 device/scripts/dual-root-patch.py

echo "== select Xcode"
XCODE_DEV=""
if [ -n "${DEVELOPER_DIR:-}" ] && [ -d "$DEVELOPER_DIR" ]; then
  XCODE_DEV="$DEVELOPER_DIR"
elif [ -d "/Applications/Xcode_26.6.app/Contents/Developer" ]; then
  XCODE_DEV="/Applications/Xcode_26.6.app/Contents/Developer"
elif [ -d "/Applications/Xcode-26.6.app/Contents/Developer" ]; then
  XCODE_DEV="/Applications/Xcode-26.6.app/Contents/Developer"
else
  LATEST_26=$(ls -d /Applications/Xcode[_-]26.*.app 2>/dev/null | sort -V | tail -n 1 || true)
  if [ -n "$LATEST_26" ] && [ -d "$LATEST_26/Contents/Developer" ]; then
    XCODE_DEV="$LATEST_26/Contents/Developer"
  elif [ -d "/Applications/Xcode.app/Contents/Developer" ]; then
    XCODE_DEV="/Applications/Xcode.app/Contents/Developer"
  fi
fi
[ -n "$XCODE_DEV" ] || { echo "No usable Xcode installation found under /Applications" >&2; exit 1; }
export DEVELOPER_DIR="$XCODE_DEV"
xcodebuild -version
xcrun --sdk iphoneos --show-sdk-version
ls -d /Applications/Xcode*.app

echo "== LLVM/toolchain"
LLVM_PREFIX=""
for cand in /opt/homebrew/opt/llvm /opt/homebrew/opt/llvm@22 /opt/homebrew/opt/llvm@21 /opt/homebrew/opt/llvm@20 /opt/homebrew/opt/llvm@18; do
  if [ -x "$cand/bin/clang" ] && [ -x "$cand/bin/llvm-lib" ] && [ -x "$cand/bin/llvm-rc" ] && [ -x "$cand/bin/llvm-nm" ] && [ -x "$cand/bin/llvm-objcopy" ]; then
    LLVM_PREFIX="$cand"
    break
  fi
done
[ -n "$LLVM_PREFIX" ] || { echo "No usable LLVM toolchain found" >&2; exit 1; }
echo "Using LLVM toolchain: $LLVM_PREFIX"
if [ "$LLVM_PREFIX" != "/opt/homebrew/opt/llvm" ] && [ ! -e /opt/homebrew/opt/llvm ]; then
  ln -s "$LLVM_PREFIX" /opt/homebrew/opt/llvm 2>/dev/null || sudo ln -sfn "$LLVM_PREFIX" /opt/homebrew/opt/llvm
fi
LLD_LINK=""
for d in "$LLVM_PREFIX" /opt/homebrew/opt/lld /opt/homebrew/opt/lld@22 /opt/homebrew/opt/lld@20; do
  if [ -x "$d/bin/lld-link" ]; then LLD_LINK="$d/bin/lld-link"; break; fi
done
if [ -z "$LLD_LINK" ]; then
  brew install lld || true
  for d in "$(brew --prefix lld 2>/dev/null || true)" /opt/homebrew/opt/lld; do
    if [ -n "$d" ] && [ -x "$d/bin/lld-link" ]; then LLD_LINK="$d/bin/lld-link"; break; fi
  done
fi
[ -n "$LLD_LINK" ] || { echo "No usable lld-link found" >&2; exit 1; }
echo "Using lld-link: $LLD_LINK"
BISON_PREFIX="$(brew --prefix bison)"
export PATH="$BISON_PREFIX/bin:$PATH"

TOOLCHAIN_DIR="$ROOT/uefi-toolchain"
mkdir -p "$TOOLCHAIN_DIR"
for name in clang llvm-lib llvm-rc llvm-nm llvm-objcopy; do
  ln -sf "$LLVM_PREFIX/bin/$name" "$TOOLCHAIN_DIR/$name"
done
ln -sf "$LLD_LINK" "$TOOLCHAIN_DIR/lld-link"

export CLANG_BIN="$TOOLCHAIN_DIR/"
export NATIVE_METAL_DIR="$ROOT/NativeMetal"
export UNIXNU_NATIVEMETAL_DIR="$ROOT/NativeMetal"

RUST_CHANNEL="stable"
if [ -f "NativeMetal/rust-toolchain.toml" ]; then
  PARSED=$(python3 - <<'PY'
import tomllib
from pathlib import Path
tc = tomllib.loads(Path('NativeMetal/rust-toolchain.toml').read_text()).get('toolchain', {})
print(tc.get('channel', 'stable'))
PY
)
  [ -n "$PARSED" ] && RUST_CHANNEL="$PARSED"
fi
rustup toolchain install "$RUST_CHANNEL" --profile minimal --component rust-src
rustup default "$RUST_CHANNEL"
export PATH="$HOME/.cargo/bin:$PATH"

ok=1
for t in clang xcodebuild make git ninja cmake dtc fdtget fdtput aea compression_tool mformat mcopy ipsw unifdef zstd; do
  command -v "$t" >/dev/null || { echo "missing tool: $t"; ok=0; }
done
for t in lld-link llvm-lib llvm-rc llvm-nm llvm-objcopy; do
  [ -x "$TOOLCHAIN_DIR/$t" ] || { echo "missing LLVM tool: $t"; ok=0; }
done
[ "$ok" = 1 ]

export UNIXNU_IPSW_JOBS=16
export UNIXNU_UNIQUE_CHIP_ID=7b4e2c19
export UNIXNU_LAB_PASSWORD=password
export XNU_EXTRA_CFLAGS="-Wno-reserved-identifier -Wno-pre-c11-compat -Wno-missing-designated-field-initializers -Wno-suggest-override -Wno-unnecessary-virtual-specifier -Wno-suggest-destructor-override -Wno-ms-bitfield-padding -D__ARM_ARCH_8_2__=1"

echo "== restore initialized Data seed"
WORK_DIR="$ROOT/UniXNU/out/sheng/macos-27.3-26C5035r/sheng_macos"
mkdir -p "$WORK_DIR/runtime"
if [ ! -f "$WORK_DIR/runtime/data.dbr" ]; then
  curl -fsSL "https://github.com/Loewewe/sheng-dual/releases/download/macos-data-seed-v1/data.dbr" -o "$WORK_DIR/runtime/data.dbr"
fi
echo "32cc8a1f8bfd5195e89421a5be9b5db1a58608e1da22aee2de6e1aad520209ab  $WORK_DIR/runtime/data.dbr" | shasum -a 256 -c -

echo "== extract firmware and fingerprint TAs before runtime staging"
(cd "$ROOT/device" && python3 scripts/download-sheng-firmware.py && python3 scripts/extract-sheng-firmware.py --delete-archive)

echo "== prepare installation"
cd "$ROOT/UniXNU"
export UNIXNU_ROOT="$ROOT/UniXNU"
./unixnu defconfig sheng_macos_defconfig -D ../device --os macos-27
./unixnu fetch --os macos-27
python3 ../device/scripts/prepare-macos-install.py

echo "== build images"
cd "$ROOT/device"
scripts/package.sh \
  --os macos-27 \
  --page-size 16k \
  --ram 12gb \
  --gpu-backend native \
  --unixnu ../UniXNU \
  --uefi ../uefi-sheng

if [ "${UNIXNU_SKIP_ROOT_STORAGE:-0}" != "1" ]; then
echo "== build root storage"
cd "$ROOT/UniXNU"
python3 - <<'PY'
import subprocess, sys
sys.path.insert(0, 'scripts')
from unixnu.cli import parser
from unixnu.config import Context
ctx = Context(parser().parse_args(['build', 'userdata', '-D', '../device', '--os', 'macos-27']))
objects = []
for window in ctx.board['userdata']['windows']:
    name = window['name']
    objects += ['--object', f'{name}.vroot={ctx.tree}/build/verified-root-{name}/hashes.bin']
subprocess.run(['./unixnu', 'build', 'userdata', '--os', 'macos-27', *objects], check=True)
PY
else
  echo "== skip root storage (UNIXNU_SKIP_ROOT_STORAGE=1)"
fi

echo "== stage artifacts"
WORK_DIR="$ROOT/UniXNU/out/sheng/macos-27.3-26C5035r/sheng_macos"
mkdir -p "$ROOT/artifacts"
cp "$WORK_DIR"/boot/boot*.img "$WORK_DIR/payload/payload.img" "$WORK_DIR/kernel/kernel.macho" "$WORK_DIR/package.manifest.json" "$ROOT/artifacts/"
[ -f "$WORK_DIR/runtime/data.dbr" ] && cp "$WORK_DIR/runtime/data.dbr" "$ROOT/artifacts/"
if [ -f "$WORK_DIR/userdata/userdata-root.img" ]; then
  cp "$WORK_DIR/userdata/userdata-root.json" "$ROOT/artifacts/"
  zstd -T0 -3 --sparse "$WORK_DIR/userdata/userdata-root.img" -o "$ROOT/artifacts/userdata-root.img.zst"
fi
ls -lh "$ROOT/artifacts"
