# Build environment for the ChaCha kernel, boot image and SD card rootfs.
#   docker build -t chacha-build .
#   docker run --rm --privileged -v "$PWD":/src \
#       -v ~/.ssh/id_ed25519.pub:/key.pub:ro -e AUTHORIZED_KEYS=/key.pub chacha-build
# --privileged: the rootfs step needs chroot with /dev and /proc, a loop mount
# and (if the host has none) a qemu-arm binfmt entry. See README, "Building in Docker".
FROM debian:trixie-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
	ca-certificates curl git gcc libc6-dev make perl python3 bc binutils \
	e2fsprogs mkbootimg qemu-user sudo xz-utils \
	&& rm -rf /var/lib/apt/lists/*

COPY docker/entrypoint.sh /usr/local/bin/chacha-build-entrypoint
WORKDIR /src
ENTRYPOINT ["/usr/local/bin/chacha-build-entrypoint"]
CMD ["scripts/chacha-install.sh", "build"]
