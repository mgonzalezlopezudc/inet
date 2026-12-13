#!/bin/sh
# SPDX-License-Identifier: LGPL-3.0-or-later
# Keep the fixture files and results available for inspection after the run.
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)
experiment=${1:-}
case "$experiment" in
    tcpcl) fixture=tests/protocol/dtn/BundleTcpSession.test
           runs=0..17 ;;
    waypoint) fixture=doc/project/evidence/protocol/bpv7/BundleWaypoint.test
              runs=0..8 ;;
    *) echo "Usage: sh run_contacts.sh tcpcl|waypoint" >&2; exit 2 ;;
esac
work=$(mktemp -d)
opp_test gen -w "$work" "$root/$fixture"
cd "$work/$(basename "$fixture" .test)"
echo "Experiment directory: $PWD"
# The default INET build omits the optional OpenSSL provider.
set -- -I"$root/src" -L"$root/src" -lINET
if [ "$experiment" = waypoint ]; then
    if ! grep -Fq 'dtn/security/BundleSecurity.o' "$root/src/Makefile"; then
        cp "$root/src/inet/applications/dtn/security/BundleSecurity.cc" .
    fi
    set -- "$@" -lcrypto
fi
opp_makemake -o contacts "$@"
make MODE=release -j2
./contacts -u Cmdenv -n ".:$root/src" -f omnetpp.ini -r "$runs"
# Check each published scalar expectation before printing the comparison.
awk '/^%contains: case-/ { file = $2; getline; print file, $0 }' "$root/$fixture" |
while read -r file expected; do
    grep -Fxq "$expected" "$file" || { echo "Mismatch in $file: $expected" >&2; exit 1; }
done
grep -E ' (sentSegments|acknowledged|delivered|idleTimeouts|expired|refusedSize|reassembledDelivered) ' case-*.sca
