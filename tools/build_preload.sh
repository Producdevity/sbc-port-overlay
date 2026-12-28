#!/bin/sh
# SPDX-License-Identifier: MIT
# Builds libspo_preload.so for AArch64 devices with glibc 2.27 or newer. Needs Docker with ARM64 support.
# Usage: tools/build_preload.sh OUTPUT_DIR
set -eu

[ $# -eq 1 ] || {
    echo "usage: $0 OUTPUT_DIR" >&2
    exit 2
}
root=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$1"
out=$(cd "$1" && pwd)

docker build -q --platform linux/arm64 -t spo-preload-build - > /dev/null << 'EOF'
FROM debian@sha256:b0c91cc181796d34c53f7ea106fbcddaf87f3e601cc371af6a24a019a489c980
RUN printf 'deb [check-valid-until=no] http://snapshot.debian.org/archive/%s main\n' \
      'debian/20250101T000000Z bullseye' 'debian/20250101T000000Z bullseye-backports' \
      'debian-security/20250101T000000Z bullseye-security' > /etc/apt/sources.list && \
    apt-get -o Acquire::Retries=2 update && \
    DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      gcc libc6-dev libsdl2-dev make pkg-config cmake/bullseye-backports cmake-data/bullseye-backports && \
    find /var/lib/apt/lists -type f -delete
EOF

docker run --rm --platform linux/arm64 -u "$(id -u):$(id -g)" -v "$root:/src:ro" -v "$out:/out" spo-preload-build sh -ec '
  cmake -S /src -B /tmp/build -DCMAKE_BUILD_TYPE=Release -DSPO_BUILD_PRELOAD=ON -DSPO_BUILD_TESTS=OFF > /dev/null
  cmake --build /tmp/build --target spo_preload
  newest=$( (echo GLIBC_2.27; objdump -T /tmp/build/libspo_preload.so | grep -o "GLIBC_[0-9.]*") | sort -V | tail -n 1)
  [ "$newest" = GLIBC_2.27 ] || { echo "libspo_preload.so needs $newest, newer than GLIBC_2.27" >&2; exit 1; }
  strip --strip-unneeded -o /out/libspo_preload.so /tmp/build/libspo_preload.so'
echo "$out/libspo_preload.so"
