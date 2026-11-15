/*
 * chacha-fbflush - push the framebuffer to the HTC ChaCha panel for programs
 * that only write to mmapped /dev/fb0, such as the X fbdev driver. msm_fb
 * updates the panel only on FBIOPAN_DISPLAY, plain writes stay invisible.
 *
 * usage: chacha-fbflush [-i INTERVAL_MS]    (default 100)
 *
 * Each pan is a full-screen DMA. Stop this program when X exits.
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <linux/fb.h>

int main(int argc, char **argv)
{
	struct fb_var_screeninfo var;
	struct timespec ts;
	int interval = 100, c, fd;

	while ((c = getopt(argc, argv, "i:")) != -1) {
		if (c != 'i') {
			fprintf(stderr, "usage: %s [-i INTERVAL_MS]\n", argv[0]);
			return 2;
		}
		interval = atoi(optarg);
	}
	if (interval < 10)
		interval = 10;
	ts.tv_sec = interval / 1000;
	ts.tv_nsec = (interval % 1000) * 1000000L;

	fd = open("/dev/fb0", O_RDWR);
	if (fd < 0) {
		perror("/dev/fb0");
		return 1;
	}
	for (;;) {
		/* read each time: X or the console may have moved the offset */
		if (ioctl(fd, FBIOGET_VSCREENINFO, &var) < 0 ||
		    ioctl(fd, FBIOPAN_DISPLAY, &var) < 0) {
			perror("fb0");
			return 1;
		}
		nanosleep(&ts, NULL);
	}
}
