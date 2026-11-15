/*
 * chacha-touchmouse - make the HTC ChaCha LCD touchscreen a pointer for X.
 * The cy8c touchscreen speaks multitouch protocol A only (no ABS_X/BTN_TOUCH),
 * which the X evdev driver does not use as a pointer. This reads it (without
 * grabbing, chacha-touchkeys keeps its key strip) and feeds a uinput device
 * "chacha-touchmouse": the first contact above the key strip is the pointer,
 * finger down = left button. Scaling to the screen is X's job (evdev
 * "Calibration"), the raw values pass through.
 *
 * usage: chacha-touchmouse [-d] [-y YMIN]
 *   -y YMIN: raw Y at which the key strip starts (default 700, as touchkeys)
 *   -d: debug, print raw touches
 */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <linux/input.h>
#include <linux/uinput.h>

static int ufd;

static int open_touchscreen(void)
{
	char path[64], name[64];
	struct dirent *de;
	DIR *d = opendir("/dev/input");
	int fd;

	if (!d)
		return -1;
	while ((de = readdir(d))) {
		if (strncmp(de->d_name, "event", 5))
			continue;
		snprintf(path, sizeof(path), "/dev/input/%s", de->d_name);
		fd = open(path, O_RDONLY);
		if (fd < 0)
			continue;
		if (ioctl(fd, EVIOCGNAME(sizeof(name)), name) >= 0 &&
		    strstr(name, "cy8c-touchscreen")) {
			closedir(d);
			return fd;
		}
		close(fd);
	}
	closedir(d);
	return -1;
}

static void emit(int type, int code, int value)
{
	struct input_event ev;

	memset(&ev, 0, sizeof(ev));
	ev.type = type;
	ev.code = code;
	ev.value = value;
	if (write(ufd, &ev, sizeof(ev)) < 0)
		perror("uinput write");
}

static int setup_uinput(int ymin)
{
	struct uinput_user_dev dev;

	ufd = open("/dev/uinput", O_WRONLY);
	if (ufd < 0)
		ufd = open("/dev/input/uinput", O_WRONLY);
	if (ufd < 0)
		return -1;
	ioctl(ufd, UI_SET_EVBIT, EV_KEY);
	ioctl(ufd, UI_SET_EVBIT, EV_ABS);
	ioctl(ufd, UI_SET_EVBIT, EV_SYN);
	ioctl(ufd, UI_SET_KEYBIT, BTN_LEFT);
	ioctl(ufd, UI_SET_ABSBIT, ABS_X);
	ioctl(ufd, UI_SET_ABSBIT, ABS_Y);
	memset(&dev, 0, sizeof(dev));
	snprintf(dev.name, UINPUT_MAX_NAME_SIZE, "chacha-touchmouse");
	dev.id.bustype = BUS_VIRTUAL;
	dev.absmax[ABS_X] = 1023;
	dev.absmax[ABS_Y] = ymin - 1;
	if (write(ufd, &dev, sizeof(dev)) != sizeof(dev))
		return -1;
	return ioctl(ufd, UI_DEV_CREATE);
}

int main(int argc, char **argv)
{
	struct input_event ev;
	int tfd, opt, debug = 0, ymin = 700;
	int x = -1, y = -1, pressure = 0, hx = -1, hy = -1, down = 0;

	while ((opt = getopt(argc, argv, "dy:")) != -1) {
		if (opt == 'd')
			debug = 1;
		else if (opt == 'y')
			ymin = atoi(optarg);
		else {
			fprintf(stderr, "usage: %s [-d] [-y YMIN]\n", argv[0]);
			return 2;
		}
	}
	tfd = open_touchscreen();
	if (tfd < 0) {
		fprintf(stderr, "cy8c-touchscreen not found\n");
		return 1;
	}
	if (setup_uinput(ymin) < 0) {
		perror("uinput");
		return 1;
	}

	while (read(tfd, &ev, sizeof(ev)) == sizeof(ev)) {
		if (ev.type == EV_ABS) {
			if (ev.code == ABS_MT_POSITION_X)
				x = ev.value;
			else if (ev.code == ABS_MT_POSITION_Y)
				y = ev.value;
			else if (ev.code == ABS_MT_TOUCH_MAJOR || ev.code == ABS_MT_PRESSURE)
				pressure = ev.value;
		} else if (ev.type == EV_SYN && ev.code == SYN_MT_REPORT) {
			/* first contact on the LCD part is the pointer */
			if (pressure > 0 && x >= 0 && y >= 0 && y < ymin && hx < 0) {
				hx = x;
				hy = y;
			}
			if (debug && pressure > 0)
				fprintf(stderr, "touch x=%d y=%d p=%d\n", x, y, pressure);
			x = y = -1;
			pressure = 0;
		} else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
			if (hx >= 0) {
				emit(EV_ABS, ABS_X, hx);
				emit(EV_ABS, ABS_Y, hy);
			}
			if ((hx >= 0) != down) {
				down = hx >= 0;
				emit(EV_KEY, BTN_LEFT, down);
			}
			emit(EV_SYN, SYN_REPORT, 0);
			hx = hy = -1;
		}
	}
	perror("read");
	return 1;
}
