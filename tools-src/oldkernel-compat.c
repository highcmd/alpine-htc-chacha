/*
 * oldkernel-compat - LD_PRELOAD shim for GLib programs (XFCE) on the HTC
 * ChaCha's old kernel. Without it GLib thinks existing files are missing
 * (g_file_query_exists), e.g. xfdesktop: "Could not create the desktop
 * folder: File exists".
 *  - faccessat(AT_SYMLINK_NOFOLLOW): musl needs faccessat2 (kernel 5.8) and
 *    fails with EINVAL; existence checks are answered with fstatat().
 *  - statx/fstatat(AT_NO_AUTOMOUNT): no statx (kernel 4.11), and the kernel
 *    rejects the flag in musl's fstatat fallback; it is dropped (no autofs here).
 *
 * Build: gcc -shared -fPIC -O2 -o liboldkernel-compat.so oldkernel-compat.c
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#define NEXT(name) do { if (!real_##name) \
	real_##name = (__typeof__(real_##name))dlsym(RTLD_NEXT, #name); } while (0)

static int (*real_faccessat)(int, const char *, int, int);
static int (*real_fstatat)(int, const char *, struct stat *, int);
static int (*real_statx)(int, const char *, int, unsigned, struct statx *);

int fstatat(int fd, const char *path, struct stat *st, int flag)
{
	NEXT(fstatat);
	return real_fstatat(fd, path, st, flag & ~AT_NO_AUTOMOUNT);
}

int statx(int fd, const char *path, int flag, unsigned mask, struct statx *stx)
{
	NEXT(statx);
	return real_statx(fd, path, flag & ~AT_NO_AUTOMOUNT, mask, stx);
}

int faccessat(int fd, const char *path, int mode, int flag)
{
	struct stat st;

	if (flag & AT_SYMLINK_NOFOLLOW) {
		if (mode == F_OK)
			return fstatat(fd, path, &st, AT_SYMLINK_NOFOLLOW);
		flag &= ~AT_SYMLINK_NOFOLLOW;
	}
	NEXT(faccessat);
	return real_faccessat(fd, path, mode, flag);
}
