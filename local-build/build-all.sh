#!/bin/zsh
# Build all four Miryoku ZMK images (Typeractive Corne + Corne-ish Zen v2).
#
# Portable: paths come from env vars with defaults matching the original
# local setup, so it works as-is here and is overridable elsewhere.
#   ZMK_DIR        west topdir (the zmk checkout). default: $HOME/Projects/zmk-build/zmk
#   WEST           west binary. default: $HOME/Projects/zmk-build/.venv/bin/west
#   ARM_TOOLCHAIN  gnuarmemb toolchain root (contains bin/arm-none-eabi-gcc)
#   OUT            output dir for .uf2s. default: $HOME/Projects/zmk-build/firmware
# MIRYOKU_DIR (this repo) is derived from the script location.
#
# Hardened so failures are unmissable even when piped through `tail`
# (which discards exit codes).
set -euo pipefail

SCRIPT_DIR=${0:A:h}
MIRYOKU_DIR=${MIRYOKU_DIR:-${SCRIPT_DIR:h}}          # repo root = local-build/..
ZMK_DIR=${ZMK_DIR:-$HOME/Projects/zmk-build/zmk}
WEST=${WEST:-$HOME/Projects/zmk-build/.venv/bin/west}
ARM_TOOLCHAIN=${ARM_TOOLCHAIN:-$HOME/Projects/zmk-build/arm/arm-gnu-toolchain-14.2.rel1-darwin-x86_64-arm-none-eabi}
OUT=${OUT:-$HOME/Projects/zmk-build/firmware}

export ZEPHYR_TOOLCHAIN_VARIANT=gnuarmemb
export GNUARMEMB_TOOLCHAIN_PATH=$ARM_TOOLCHAIN
export PATH="$ARM_TOOLCHAIN/bin:$PATH"
CFG=$MIRYOKU_DIR/config
cd "$ZMK_DIR"
mkdir -p "$OUT"

CURRENT=""   # which target is in flight, for the failure banner

fail() {
  echo ""
  echo "##############################################################"
  echo "########## BUILD FAILED${CURRENT:+ during: $CURRENT} ##########"
  echo "##############################################################"
  echo "(no/partial firmware written; existing .uf2 files are stale)"
  exit 1
}
trap fail ERR

build() {  # name  board  shield(optional)
  local name=$1 board=$2 shield=${3:-}
  CURRENT=$name
  echo "=================== BUILDING $name ==================="
  local args=(-p -s app -d build/$name -b $board --
    -DZMK_CONFIG=$CFG
    -DBOARD_ROOT=$ZMK_DIR/app/module
    -DSHIELD_ROOT=$ZMK_DIR/app
    -DDTS_ROOT=$ZMK_DIR/app/module
    "-DEXTRA_CONF_FILE=$CFG/pointing.conf;$CFG/no_deep_sleep.conf"
    -DZMK_EXTRA_MODULES=$MIRYOKU_DIR/modules/miryoku-strata)
  [[ -n $shield ]] && args+=(-DSHIELD="$shield")
  $WEST build "${args[@]}"
  [[ -f build/$name/zephyr/zmk.uf2 ]] || { echo "missing zmk.uf2 for $name"; return 1; }
  cp build/$name/zephyr/zmk.uf2 "$OUT/$name.uf2"
  echo ">>> $name -> $OUT/$name.uf2"
}

# v0.3.0 (pinned, see CUSTOM_BUILD.md) uses flat board names, not the
# board/soc/variant form that newer ZMK main accepts.
# The key helper's data (modules/miryoku-strata/src/helper_data.c) comes from
# the keymap too; refresh it before compiling.
CURRENT="key helper data"
python3 "$MIRYOKU_DIR/cheatsheet/build.py" --helper-only

build corne_left             nice_nano_v2            "corne_left nice_view_adapter nice_view"
build corne_right            nice_nano_v2            "corne_right nice_view_adapter nice_view"
# The Zen's Miryoku Strata screen needs ZMK's corneish_zen board patched to
# leave out its own status screen (see modules/miryoku-strata/README.md).
# Applied once to the local ZMK checkout; a no-op when it is already there.
ZEN_PATCH=$MIRYOKU_DIR/patches/zmk-corneish-zen-miryoku-strata.patch
if git -C "$ZMK_DIR" apply --check "$ZEN_PATCH" 2>/dev/null; then
  git -C "$ZMK_DIR" apply "$ZEN_PATCH"
  echo ">>> applied $ZEN_PATCH to $ZMK_DIR"
elif ! git -C "$ZMK_DIR" apply --check -R "$ZEN_PATCH" 2>/dev/null; then
  CURRENT="Zen patch"; echo "Zen patch does not apply to $ZMK_DIR (is it ZMK v0.3.0?)"; false
fi
build corneish_zen_v2_left   corneish_zen_v2_left
build corneish_zen_v2_right  corneish_zen_v2_right

# Regenerate the keymap cheat sheet from the same sources these images were
# built from, so the reference can never describe a firmware you aren't running.
CURRENT="keymap cheat sheet"
SHEET=$MIRYOKU_DIR/cheatsheet/miryoku-cheatsheet.html
python3 "$MIRYOKU_DIR/cheatsheet/build.py"
cp "$SHEET" "$OUT/"
echo ">>> cheat sheet -> $OUT/miryoku-cheatsheet.html"

# If the Hammerspoon HUD is installed, refresh it in place too.
if [[ -d $HOME/.hammerspoon ]]; then
  cp "$SHEET" "$HOME/.hammerspoon/"
  echo ">>> cheat sheet -> ~/.hammerspoon/ (reload Hammerspoon to pick it up)"
fi

trap - ERR
echo ""
echo "############################################"
echo "########## BUILD SUCCESS (4/4) #############"
echo "############################################"
ls -lh "$OUT"
