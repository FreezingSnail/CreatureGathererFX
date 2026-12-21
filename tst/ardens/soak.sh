#!/bin/bash
# From the game root after make full. These CPU probes depend on linked
# instruction addresses. A different image needs a fresh disassembly review.
set -euo pipefail
shasum -a 256 -c <<'HASHES'
bbb455ac843072a7d7e5a8da54304fe73e846a1ff99f416de71f9d29f758e82e  build/CreatureGathererFX.ino.hex
eaaf08923fda3161a42762e2af65d995f7a679f36cdf929d810e548290ef9c81  dist/fxdata-data.bin
2d864c0b789a43214eee8524d3182075125e5ca2cd527f3582ec87ffd94076bc  dist/fxdata-save.bin
HASHES

out="$PWD/build/soak"
mkdir -p "$out"
a="${ARDENS_SOURCE:-$HOME/code/arduboy/Ardens}"
# Use the existing CMake Unix Makefiles build's ABI and dependencies.
# Rebase include paths if the build tree has moved since configuration.
old=$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$a/build/CMakeCache.txt")
flags=$(sed -nE 's/^CXX_(DEFINES|INCLUDES|FLAGS) = //p' \
    "$a/build/CMakeFiles/ardensdebuggerlib.dir/flags.make" | sed "s|$old|$a|g")
libs=$(sed 's/^.*-o integration_tests  *//' "$a/build/CMakeFiles/integration_tests.dir/link.txt")
cp "$a/src/absim_arduboy.cpp" "$out"
sed -E 's/auto const\& i = (decoded|merged)_prog/observe(pc, cycle_count, data.data()); auto const\& i = \1_prog/' \
    "$a/src/absim_atmega32u4.hpp" >"$out/absim_atmega32u4.hpp"
sed '
s/data_to_send = read_byte(current_addr);/readFX(current_addr); data_to_send = read_byte(current_addr);/
s/program_byte(current_addr, byte);/++programBytes; program_byte(current_addr, byte);/
s/current_addr \&= 0xfff000;/++erases; current_addr \&= 0xfff000;/
s/command = CMD_PAGE_PROGRAM;/++writes; command = CMD_PAGE_PROGRAM;/
s/command = CMD_READ_DATA;/++reads; command = CMD_READ_DATA;/
' "$a/src/absim_w25q128.hpp" >"$out/absim_w25q128.hpp"
if [[ $(grep -c 'observe(pc,' "$out/absim_atmega32u4.hpp") != 2 ||
      $(grep -Ec 'readFX|\+\+(programBytes|erases|writes|reads);' "$out/absim_w25q128.hpp") != 5 ]]; then
    echo "Ardens observer sites changed. Review the CPU and SPI paths." >&2
    exit 1
fi
cp tst/ardens/soak.cpp "$out/probe.cpp"
(cd "$a/build" && c++ $flags "$out/probe.cpp" -o "$out/probe" $libs)
"$out/probe"
