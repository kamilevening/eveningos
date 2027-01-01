#!/bin/sh
# Run from the project root. Reconfigure the same build directory on purpose.
set -eu
make PRODUCT="Motor Controller" PROMPT="motor>"
test "$(printf 'version\n' | ./build/eveningos | tail -1)" = "Motor Controller 0.5.13-dev"
grep -Fq '"motor> "' build/generated/eveningos/branding.hpp
make
test "$(printf 'version\n' | ./build/eveningos | tail -1)" = "EveningOS 0.5.13-dev"
grep -Fq '"evening@device:/$ "' build/generated/eveningos/branding.hpp
