#!/bin/bash
#
# Builds the Linux module and packs release/resemiclip-<version>.zip.
# It runs in a container of Debian 10: a newer system would build a module that asks for a newer glibc.
#
#   docker run --rm -v "$PWD:/src" debian:10-slim bash /src/build-release.sh
#
# From Git Bash on Windows with MSYS_NO_PATHCONV=1 in front of it.
set -euo pipefail

# 2.4.3 loads on every server with this glibc, newer versions have to do the same
MAX_GLIBC=2.1.3
SRC=$(cd "$(dirname "$0")" && pwd)
BUILD=/tmp/build

number() { sed -n "s/^#define VERSION_$1[[:space:]]*\([0-9]*\).*/\1/p" "$SRC/version/version.h"; }
version=$(number MAJOR).$(number MINOR).$(number MAINTENANCE)
if ! grep -F "## [\`$version\`]" "$SRC/CHANGELOG.md" > /dev/null; then
	echo "CHANGELOG.md has no section for $version"
	exit 1
fi

echo "==== tools"
export DEBIAN_FRONTEND=noninteractive
# Debian 10 is only in the archive any more
cat > /etc/apt/sources.list <<-END
	deb http://archive.debian.org/debian buster main
	deb http://archive.debian.org/debian-security buster/updates main
END
for attempt in 1 2 3; do
	if apt-get -o Acquire::Check-Valid-Until=false -o Acquire::Retries=3 update -qq &&
		apt-get -o Acquire::Retries=3 install -y -qq --no-install-recommends g++-multilib make cmake binutils git zip > /dev/null; then
		break
	fi
	[ "$attempt" -lt 3 ] || exit 1
	sleep $((attempt * 20))
done

echo "==== build"
# the folder belongs to somebody else than the container's user, and Windows keeps no file modes
git config --global --add safe.directory "$SRC"
git config --global core.fileMode false
cmake -S "$SRC" -B "$BUILD"
make -C "$BUILD" -j"$(nproc)"

echo "==== check of the module"
module="$BUILD/resemiclip_mm_i386.so"
readelf -h "$module" | grep "Intel 80386"
for function in GiveFnptrsToDll Meta_Query Meta_Attach Meta_Detach; do
	nm -D --defined-only "$module" | grep " T $function$" || { echo "$function is not exported"; exit 1; }
done
ldd -r "$module" > "$BUILD/ldd.txt" 2>&1
if grep -i "undefined symbol\|not found" "$BUILD/ldd.txt"; then
	exit 1
fi
glibc=$(objdump -T "$module" | grep -o 'GLIBC_[0-9.]*' | sed 's/GLIBC_//' | sort -uV | tail -1)
echo "needs glibc $glibc"
if [ "$(printf '%s\n' "$glibc" "$MAX_GLIBC" | sort -V | tail -1)" != "$MAX_GLIBC" ]; then
	echo "that is newer than $MAX_GLIBC"
	exit 1
fi

echo "==== package"
folder="$BUILD/package/addons/resemiclip"
mkdir -p "$folder" "$SRC/release"
cp -r "$SRC/dist/." "$folder/"
cp "$module" "$folder/"
chmod 755 "$folder/resemiclip_mm_i386.so"
rm -f "$SRC/release/"*
(cd "$BUILD/package" && zip -qr "$SRC/release/resemiclip-$version.zip" addons)
(cd "$SRC/release" && sha256sum *.zip > SHA256SUMS && cat SHA256SUMS)
echo "$version" > "$SRC/release/version"
