#!/bin/sh
# Build fbDOOM (Doom straight on /dev/fb0) for the phone with the gcc of the armhf
# chroot from build-cdda.sh, run through qemu-user (no root needed).
#   scripts/build-doom.sh  -> out/fbdoom (phone: /usr/local/bin) and
#                             out/doom1.wad (phone: /usr/share/games/doom)
# config/fbdoom-chacha.patch: full-screen 480x300, msm_fb pan updates, ChaCha keys.
set -e
. "$(dirname "$0")/env.sh"

FBDOOM_REPO=https://github.com/maximevince/fbDOOM.git
FBDOOM_COMMIT=e52885ff8a4cba99586c33b09339a9a56a69c041
# Doom 1.9 shareware, freely distributable; Debian packages it unmodified
WAD_DEB=https://deb.debian.org/debian/pool/non-free/d/doom-wad-shareware/doom-wad-shareware_1.9.fixed-5_all.deb
WAD_MD5=f0cefca49926d00903cf57551d901abe
CH=$WORK/cdda/chroot
SRC=$WORK/doom/fbDOOM

[ -x "$CH/usr/bin/gcc" ] || die "no armhf chroot: run sudo scripts/build-cdda.sh once (it creates it)"
if [ ! -d "$SRC" ]; then
	git clone -q "$FBDOOM_REPO" "$SRC"
	git -C "$SRC" checkout -q $FBDOOM_COMMIT
	git -C "$SRC" apply "$TOP/config/fbdoom-chacha.patch"
fi

cd "$SRC/fbdoom"
SRCS="i_video_fbdev.c i_input_tty.c $(sed -n 's/^SRC_DOOM = //p' Makefile | sed 's/\.o/.c/g')"
mkdir -p "$OUT"
echo ">> compiling (qemu)"
QEMU_LD_PREFIX=$CH qemu-arm-static "$CH/usr/bin/gcc" -std=gnu99 -O2 -s -w \
	-DNORMALUNIX -DLINUX -DSNDSERV $SRCS -o "$OUT/fbdoom" -lm
ls -l "$OUT/fbdoom"

if [ ! -f "$OUT/doom1.wad" ]; then
	echo ">> doom1.wad (shareware)"
	rm -rf "$WORK/doom/wad" && mkdir -p "$WORK/doom/wad"
	curl -sfL -o "$WORK/doom/wad/wad.deb" "$WAD_DEB"
	dpkg-deb -x "$WORK/doom/wad/wad.deb" "$WORK/doom/wad/x"
	echo "$WAD_MD5  $WORK/doom/wad/x/usr/share/games/doom/doom1.wad" | md5sum -c --quiet
	cp "$WORK/doom/wad/x/usr/share/games/doom/doom1.wad" "$OUT/"
fi
ls -l "$OUT/doom1.wad"
