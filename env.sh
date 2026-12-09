# Source this before building:  source env.sh
# Uses PICO_SDK_PATH / PICO_TOOLCHAIN_PATH if already set; otherwise looks for
# ./pico-sdk (or ../pico-sdk) and an Arm GNU toolchain in ./toolchain (or ../toolchain).
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" && pwd)"
if [ -z "$PICO_SDK_PATH" ]; then
  for d in "$ROOT/pico-sdk" "$ROOT/../pico-sdk"; do
    [ -d "$d" ] && export PICO_SDK_PATH="$(cd "$d" && pwd)" && break
  done
fi
if [ -z "$PICO_TOOLCHAIN_PATH" ]; then
  for base in "$ROOT/toolchain" "$ROOT/../toolchain"; do
    d="$(find "$base" -maxdepth 1 -type d -name 'arm-gnu-toolchain-*' 2>/dev/null | head -1)"
    [ -n "$d" ] && export PICO_TOOLCHAIN_PATH="$(cd "$d" && pwd)" && break
  done
fi
[ -n "$PICO_TOOLCHAIN_PATH" ] && export PATH="$PICO_TOOLCHAIN_PATH/bin:$PATH"
echo "PICO_SDK_PATH=${PICO_SDK_PATH:-<not found>}"
command -v arm-none-eabi-gcc >/dev/null || echo "arm-none-eabi-gcc not found"
