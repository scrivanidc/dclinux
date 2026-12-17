#!/bin/sh
#
# CDI.sh - build a self-booting Dreamcast CDI image of this tree
# (for GDEMU / emulators; BURN.sh is the counterpart for real CD-Rs).
#
# Usage: ./CDI.sh [output.cdi]
#   Run from anywhere; the tree is the directory this script lives in.
#   Default output: ../dclinux.cdi (next to the tree, so the image never
#   ends up inside the ISO it is built from). An existing file is replaced;
#   the intermediate .iso is always deleted.
#
# Tools: genisoimage (or mkisofs) and cdi4dc. If one is not installed, it is
# downloaded and compiled once into $DCLINUX_TOOLS (default
# ~/.cache/dclinux-tools); later runs reuse it. Building needs only a C
# compiler, make, cmake and curl or wget: the zlib and bzip2 libraries that
# genisoimage uses are built along with it.
#
# Environment:
#   GENISOIMAGE    ISO builder to use instead of the search above
#   CDI4DC         ISO->CDI converter to use instead of the search above
#   DCLINUX_TOOLS  where downloaded tools are built and kept

set -e

TREE=$(cd "$(dirname "$0")" && pwd)
TOOLS="${DCLINUX_TOOLS:-${XDG_CACHE_HOME:-$HOME/.cache}/dclinux-tools}"

# Pinned sources (tarballs are checked against these hashes).
# cdi4dc: img4dc by SiZiOUS, CMake/Linux edition by Kazade.
IMG4DC_REV=d28df15db97db1b410e52191eeb45534dcbba252
IMG4DC_URL=https://github.com/Kazade/img4dc/archive/$IMG4DC_REV.tar.gz
IMG4DC_SHA256=c207ab188dfc764f546bfa1c0da8cb98ab693a235bad96b305cce472b32ca7a0
# genisoimage: cdrkit 1.1.11, as shipped by Debian, linked statically
# against its own zlib and bzip2.
CDRKIT_URL=http://deb.debian.org/debian/pool/main/c/cdrkit/cdrkit_1.1.11.orig.tar.gz
CDRKIT_SHA256=d1c030756ecc182defee9fe885638c1785d35a2c2a297b4604c0e0dcc78e47da
ZLIB_URL=https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz
ZLIB_SHA256=9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
BZIP2_URL=https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz
BZIP2_SHA256=ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269

die() {
	echo "CDI.sh: $*" >&2
	exit 1
}

need() {
	for t in "$@"; do
		command -v "$t" >/dev/null 2>&1 || die "'$t' is needed to build the missing tools"
	done
}

# fetch URL SHA256 FILE: download once, verify, keep in $TOOLS/src
fetch() {
	mkdir -p "$TOOLS/src"
	if test ! -f "$3"; then
		echo "Downloading $1"
		if command -v curl >/dev/null 2>&1; then
			curl -fL -o "$3.part" "$1"
		elif command -v wget >/dev/null 2>&1; then
			wget -O "$3.part" "$1"
		else
			die "need curl or wget to download $1"
		fi
		mv "$3.part" "$3"
	fi
	if command -v sha256sum >/dev/null 2>&1; then
		sum=$(sha256sum "$3" | cut -d' ' -f1)
	else
		sum=$(shasum -a 256 "$3" | cut -d' ' -f1)
	fi
	if test "$sum" != "$2"; then
		rm -f "$3"
		die "checksum mismatch for $1"
	fi
}

# Old CMake projects: CMake 4 refuses minimums below 3.5 without this.
CMAKE_COMPAT=-DCMAKE_POLICY_VERSION_MINIMUM=3.5

# unpack NAME URL SHA256: fresh source tree in $TOOLS/build/NAME
unpack() {
	fetch "$2" "$3" "$TOOLS/src/$1.tar.gz"
	rm -rf "$TOOLS/build/$1"
	mkdir -p "$TOOLS/build/$1"
	tar -xzf "$TOOLS/src/$1.tar.gz" -C "$TOOLS/build/$1" --strip-components=1
}

build_cdi4dc() {
	need cc make cmake tar
	unpack img4dc "$IMG4DC_URL" "$IMG4DC_SHA256"
	mkdir -p "$TOOLS/bin"
	cmake -S "$TOOLS/build/img4dc" -B "$TOOLS/build/img4dc/build" \
		-DCMAKE_BUILD_TYPE=Release $CMAKE_COMPAT
	cmake --build "$TOOLS/build/img4dc/build" --target cdi4dc
	cp "$TOOLS/build/img4dc/build/cdi4dc/cdi4dc" "$TOOLS/bin/cdi4dc"
}

build_genisoimage() {
	need cc make cmake tar
	B="$TOOLS/build"
	DEPS="$B/deps"
	rm -rf "$DEPS"
	mkdir -p "$DEPS/include" "$DEPS/lib" "$TOOLS/bin"

	unpack zlib-1.3.1 "$ZLIB_URL" "$ZLIB_SHA256"
	(cd "$B/zlib-1.3.1" && ./configure --static --prefix="$DEPS" && make libz.a)
	cp "$B/zlib-1.3.1/libz.a" "$DEPS/lib/"
	cp "$B/zlib-1.3.1/zlib.h" "$B/zlib-1.3.1/zconf.h" "$DEPS/include/"

	unpack bzip2-1.0.8 "$BZIP2_URL" "$BZIP2_SHA256"
	make -C "$B/bzip2-1.0.8" libbz2.a CFLAGS='-O2 -D_FILE_OFFSET_BITS=64'
	cp "$B/bzip2-1.0.8/libbz2.a" "$DEPS/lib/"
	cp "$B/bzip2-1.0.8/bzlib.h" "$DEPS/include/"

	unpack cdrkit-1.1.11 "$CDRKIT_URL" "$CDRKIT_SHA256"
	# -fcommon: cdrkit predates GCC 10's -fno-common default.
	# HAVE_SYS_CAPABILITY_H: only wodim (not built here) uses libcap, but
	# its configure step insists on the header.
	cmake -S "$B/cdrkit-1.1.11" -B "$B/cdrkit-1.1.11/build" \
		-DCMAKE_BUILD_TYPE=Release -DHAVE_SYS_CAPABILITY_H=1 \
		"-DCMAKE_C_FLAGS=-fcommon -I$DEPS/include" \
		"-DCMAKE_EXE_LINKER_FLAGS=-L$DEPS/lib" $CMAKE_COMPAT
	cmake --build "$B/cdrkit-1.1.11/build" --target genisoimage
	cp "$B/cdrkit-1.1.11/build/genisoimage/genisoimage" "$TOOLS/bin/genisoimage"
}

if test ! -f "$TREE/1ST_READ.BIN" -o ! -f "$TREE/IP.BIN"; then
	die "no 1ST_READ.BIN or IP.BIN in $TREE"
fi

OUT="${1:-$TREE/../dclinux.cdi}"
OUTDIR=$(cd "$(dirname "$OUT")" && pwd)
NAME=$(basename "$OUT" .cdi)

case "$OUTDIR/" in
	"$TREE"/*) die "output must be outside the tree ($TREE)" ;;
esac

# Find the tools: environment, then PATH, then our cache, then build.
if test -z "$GENISOIMAGE"; then
	GENISOIMAGE=$(command -v genisoimage || command -v mkisofs || true)
	if test -z "$GENISOIMAGE"; then
		test -x "$TOOLS/bin/genisoimage" || build_genisoimage
		GENISOIMAGE="$TOOLS/bin/genisoimage"
	fi
fi
if test -z "$CDI4DC"; then
	CDI4DC=$(command -v cdi4dc || true)
	if test -z "$CDI4DC"; then
		test -x "$TOOLS/bin/cdi4dc" || build_cdi4dc
		CDI4DC="$TOOLS/bin/cdi4dc"
	fi
fi

WORK=$(mktemp -d)
ISO="$OUTDIR/$NAME.iso"
trap 'rm -rf "$WORK" "$ISO"' EXIT

# The bootstrap is exactly 16 sectors (32768 bytes); ignore anything an
# editor may have appended (e.g. a trailing newline).
head -c 32768 "$TREE/IP.BIN" > "$WORK/IP.BIN"

# Data track at LBA 11702, as cdi4dc expects. Skip the source staging
# directories (as BURN.sh does) and the git metadata.
"$GENISOIMAGE" -v -l -r -m '*-sources*' -m .git -m .gitignore \
	-C 0,11702 -G "$WORK/IP.BIN" -o "$ISO" "$TREE"

# Run cdi4dc from the output directory with relative names, so a Windows
# cdi4dc.exe under WSL (which cannot see Linux absolute paths) works too.
rm -f "$OUTDIR/$NAME.cdi"
(cd "$OUTDIR" && "$CDI4DC" "$NAME.iso" "$NAME.cdi")

echo "CDI: $OUTDIR/$NAME.cdi"
