#!/usr/bin/env bash
# ============================================================
#  SteamTools - Linux build (x86 + x64)
#
#  Dependency paths: SM_PATH and STEAMWORKS_PATH env vars, or deps/, ./, ../
#  search. Metamod:Source is not required (pure SourceMod extension).
#
#  Usage: ./build.sh [--no-archive]
# ============================================================
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DO_ARCHIVE=1
[[ "${1:-}" == "--no-archive" ]] && DO_ARCHIVE=0
PYTHON="${PYTHON:-python3}"

if [[ -f "${SCRIPT_DIR}/deps/sourcemod/public/smsdk_ext.h" ]]; then
  SM_PATH="${SM_PATH:-${SCRIPT_DIR}/deps/sourcemod}"
elif [[ -f "${SCRIPT_DIR}/sourcemod/public/smsdk_ext.h" ]]; then
  SM_PATH="${SM_PATH:-${SCRIPT_DIR}/sourcemod}"
elif [[ -f "${SCRIPT_DIR}/../sourcemod/public/smsdk_ext.h" ]]; then
  SM_PATH="${SM_PATH:-${SCRIPT_DIR}/../sourcemod}"
fi

if [[ -f "${SCRIPT_DIR}/deps/steamworkssdk/public/steam/steam_api.h" ]]; then
  STEAMWORKS_PATH="${STEAMWORKS_PATH:-${SCRIPT_DIR}/deps/steamworkssdk}"
elif [[ -f "${SCRIPT_DIR}/steamworkssdk/public/steam/steam_api.h" ]]; then
  STEAMWORKS_PATH="${STEAMWORKS_PATH:-${SCRIPT_DIR}/steamworkssdk}"
elif [[ -f "${SCRIPT_DIR}/../steamworkssdk/public/steam/steam_api.h" ]]; then
  STEAMWORKS_PATH="${STEAMWORKS_PATH:-${SCRIPT_DIR}/../steamworkssdk}"
fi

echo "  SourceMod     : ${SM_PATH:-<not found>}"
echo "  Steamworks SDK: ${STEAMWORKS_PATH:-<not found>}"
echo

[[ -n "${SM_PATH:-}" && -f "${SM_PATH}/public/smsdk_ext.h" ]] || { echo "[ERROR] SourceMod not found." >&2; exit 1; }
[[ -n "${STEAMWORKS_PATH:-}" && -f "${STEAMWORKS_PATH}/public/steam/steam_api.h" ]] || { echo "[ERROR] Steamworks SDK not found." >&2; exit 1; }

if ! "$PYTHON" -c "from ambuild2 import run" 2>/dev/null; then
  "$PYTHON" -m pip install --user --upgrade pip setuptools wheel
  "$PYTHON" -m pip install --user --upgrade git+https://github.com/alliedmodders/ambuild
fi

# pip --user installs the ambuild script below ~/.local/bin, which is not
# always on PATH.
if ! command -v ambuild >/dev/null 2>&1 && [[ -x "${HOME}/.local/bin/ambuild" ]]; then
  export PATH="${HOME}/.local/bin:${PATH}"
fi
command -v ambuild >/dev/null 2>&1 || { echo "[ERROR] ambuild not found." >&2; exit 1; }

if [[ "$(uname -m)" == "x86_64" ]]; then
  if ! echo 'int main(){return 0;}' | gcc -m32 -x c - -o /tmp/_st32 2>/dev/null; then
    if command -v apt-get >/dev/null 2>&1; then
      sudo apt-get update -qq && sudo apt-get install -y -qq gcc-multilib g++-multilib libstdc++6:i386 || \
        echo "[WARN] multilib install failed; 32-bit build may fail."
    fi
  fi
fi

build_one() {
  local arch="$1"
  local build_dir="${SCRIPT_DIR}/build_${arch}"
  echo "----------------------------------------"
  echo "  Building for ${arch}"
  echo "----------------------------------------"
  rm -rf "${build_dir}"
  mkdir -p "${build_dir}"
  (
    cd "${build_dir}"
    "${PYTHON}" "${SCRIPT_DIR}/configure.py" \
      --sm-path "${SM_PATH}" \
      --steamworks-path "${STEAMWORKS_PATH}" \
      --enable-optimize --arch="${arch}"
    ambuild
  )
}

build_one x86
build_one x64

echo "[STAGE] Assembling release folder..."
DIST="${SCRIPT_DIR}/dist"
rm -rf "${DIST}"
mkdir -p "${DIST}"
cp -r "${SCRIPT_DIR}/build_x86/package/addons" "${DIST}/addons"
cp -r "${SCRIPT_DIR}/build_x64/package/addons/." "${DIST}/addons/"

[[ -f "${DIST}/addons/sourcemod/extensions/steamtools.ext.so" ]] || { echo "[ERROR] 32-bit binary missing." >&2; exit 1; }
[[ -f "${DIST}/addons/sourcemod/extensions/x64/steamtools.ext.so" ]] || { echo "[ERROR] 64-bit binary missing." >&2; exit 1; }
[[ -f "${DIST}/addons/sourcemod/extensions/steamtools.autoload" ]] || : > "${DIST}/addons/sourcemod/extensions/steamtools.autoload"

VERSION="$(grep -oP '#define SMEXT_CONF_VERSION\s+"\K[^"]+' "${SCRIPT_DIR}/Extension/sdk/smsdk_config.h" || echo 1.0)"
if [[ "${DO_ARCHIVE}" == "1" ]]; then
  tar -czf "${SCRIPT_DIR}/SteamTools-${VERSION}-all-linux.tar.gz" -C "${DIST}" addons
fi
echo "[OK] Built version ${VERSION}"
echo "  dist/ -> ${DIST}"
