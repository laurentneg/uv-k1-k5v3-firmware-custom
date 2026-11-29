#!/usr/bin/env bash
# Sat FM host test: the cosine pass, the integer Doppler shift, and the
# opposite sign of the uplink. Needs a host C compiler.
set -euo pipefail
cd "$(dirname "$0")"
CC=${HOSTCC:-cc}
"$CC" -O2 -Wall -Wextra -Werror -o doppler_test doppler_test.c -lm
./doppler_test
rm -f doppler_test
