#!/bin/sh
# Prepares the container for the build scripts, then runs the command as the
# owner of /src (so work/ and out/ belong to you), with sudo for the rootfs step.
set -e
die() { echo "error: $*" >&2; exit 1; }

[ -f /src/scripts/env.sh ] || die "mount the repository at /src (-v \"\$PWD\":/src)"

# ARM binaries in the rootfs chroot run through qemu. The binfmt entry is
# kernel-wide: use the host's if it has one (it must have the F flag, as
# Debian's qemu-user-binfmt does), else register the container's qemu-arm.
BF=/proc/sys/fs/binfmt_misc
[ -e $BF/register ] || mount -t binfmt_misc binfmt_misc $BF 2>/dev/null ||
	die "no binfmt_misc: run the container with --privileged"
if [ ! -e $BF/qemu-arm ]; then
	echo ">> registering qemu-arm for binfmt_misc (stays until the host reboots)"
	printf '%s' ':qemu-arm:M::\x7fELF\x01\x01\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x02\x00\x28\x00:\xff\xff\xff\xff\xff\xff\xff\x00\xff\xff\xff\xff\xff\xff\xff\xff\xfe\xff\xff\xff:/usr/bin/qemu-arm:F' \
		> $BF/register || die "cannot register qemu-arm: run with --privileged"
fi

# /dev in a container is a snapshot: loop devices created later have no node.
[ -e /dev/loop-control ] || die "no /dev/loop-control: run the container with --privileged"
for i in $(seq 0 31); do
	[ -e /dev/loop$i ] || mknod -m 660 /dev/loop$i b 7 $i
done

uid=$(stat -c %u /src)
gid=$(stat -c %g /src)
[ "$uid" != 0 ] || exec "$@"
getent group "$gid" >/dev/null || groupadd -g "$gid" builder
getent passwd "$uid" >/dev/null || useradd -m -u "$uid" -g "$gid" -s /bin/sh builder
user=$(getent passwd "$uid" | cut -d: -f1)
echo "$user ALL=(ALL) NOPASSWD: ALL" > /etc/sudoers.d/builder
export HOME=$(getent passwd "$uid" | cut -d: -f6)
exec setpriv --reuid="$uid" --regid="$gid" --init-groups "$@"
