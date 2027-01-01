set -euo pipefail
flags=(-Iinclude -std=c11 -Wall -Wextra -pedantic -Werror -O1 -fsanitize=undefined,address -fno-sanitize-recover=all -no-pie)
export ASAN_OPTIONS=detect_leaks=0
run_case(){
 local name=$1
 shift
 gcc "${flags[@]}" "$@" -lm -o "$dir/$name"
 "$dir/$name"
}
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
run_case core tests/host/test_core.c src/core/{time,adc_math}.c
run_case pwm tests/host/test_pwm.c src/core/{time,pwm_math,pwm_unsupported}.c
run_case foc tests/host/test_foc_numeric.c src/core/foc_core.c
run_case fifo tests/host/test_foc_lan9253.c src/core/{time,foc_core,lan9253_esc}.c
run_case burst -DMCU_HAL_LAN9253_BURST tests/host/test_foc_lan9253.c src/core/{time,foc_core,lan9253_esc}.c
run_case touch tests/misra2025/touch_error.c src/core/{time,touch}.c
run_case wire -ffunction-sections -Wl,--gc-sections tests/misra2025/wire.c
