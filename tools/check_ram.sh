#!/bin/sh
# Post-build check: every named function must exist and sit in RAM (0x2...).
# A __not_in_flash_func inlined into a flash function silently runs from flash.
#   check_ram.sh <nm> <elf> <symbol>...
NM=$1; ELF=$2; shift 2
"$NM" "$ELF" | awk -v want="$*" '
    BEGIN { n = split(want, w, " "); for (i = 1; i <= n; i++) need[w[i]] = 1 }
    ($3 in need) { addr[$3] = $1 }
    END {
        bad = 0
        for (s in need) {
            if (!(s in addr))            { print "check_ram: " s " missing (inlined?)"; bad = 1 }
            else if (addr[s] !~ /^2/)    { print "check_ram: " s " at 0x" addr[s] ", not in RAM"; bad = 1 }
        }
        exit bad
    }' || exit 1
# libdvi mallocs its TMDS line buffers (3 x 3 x words per channel x 4 B,
# about 11.5 KB) at boot: with less heap the firmware stops before USB.
E=$("$NM" "$ELF" | awk '$3 == "end" { print $1 }')
L=$("$NM" "$ELF" | awk '$3 == "__HeapLimit" { print $1 }')
H=$((0x$L - 0x$E))
echo "check_ram: heap $H B"
[ "$H" -ge 16384 ] || { echo "check_ram: heap under 16384 B"; exit 1; }
