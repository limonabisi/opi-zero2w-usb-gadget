#include "hid_common.h"

static void usage(const char *prog) {
	fprintf(stderr,
		"Usage: %s [options] <command> [args...]\n"
		"\n"
		"Options:\n"
		"  --dev <path>       HID mouse device (default: /dev/hidg1)\n"
		"\n"
		"Commands:\n"
		"  move <dx> <dy>                     Move pointer relative (auto-splits >127)\n"
		"  smooth <dx> <dy> [steps] [ms]      Smooth relative move (default: 15 steps, 8ms)\n"
		"  click [left|right|middle]          Single mouse click (default: left)\n"
		"  dblclick [left|right|middle]       Double mouse click (default: left)\n"
		"  down [left|right|middle]           Press and hold mouse button\n"
		"  up                                 Release all mouse buttons\n"
		"  drag <dx> <dy> [btn] [steps] [ms]  Click, drag smoothly, and release\n"
		"  scroll <delta>                     Scroll wheel (+ up, - down)\n",
		prog);
}

int main(int argc, char **argv) {
	const char *dev = "/dev/hidg1";

	int i = 1;
	while (i < argc && strncmp(argv[i], "--", 2) == 0) {
		if (strcmp(argv[i], "--dev") == 0 && i + 1 < argc) {
			dev = argv[++i];
		} else if (strcmp(argv[i], "--help") == 0) {
			usage(argv[0]);
			return 0;
		} else {
			fprintf(stderr, "Unknown option: %s\n", argv[i]);
			usage(argv[0]);
			return 1;
		}
		i++;
	}

	if (i >= argc) {
		usage(argv[0]);
		return 1;
	}

	const char *cmd = argv[i++];
	int fd = open(dev, O_WRONLY);
	if (fd < 0) {
		perror(dev);
		return 1;
	}

	int rc = 0;
	if (strcmp(cmd, "move") == 0) {
		if (i + 1 >= argc) {
			fprintf(stderr, "Usage: move <dx> <dy>\n");
			close(fd);
			return 1;
		}
		int dx = atoi(argv[i]);
		int dy = atoi(argv[i + 1]);
		if (hid_mouse_move_rel(fd, BTN_NONE, dx, dy) < 0)
			rc = 1;
	} else if (strcmp(cmd, "smooth") == 0) {
		if (i + 1 >= argc) {
			fprintf(stderr, "Usage: smooth <dx> <dy> [steps] [ms]\n");
			close(fd);
			return 1;
		}
		int dx = atoi(argv[i]);
		int dy = atoi(argv[i + 1]);
		int steps = (i + 2 < argc) ? atoi(argv[i + 2]) : 15;
		unsigned int ms = (i + 3 < argc) ? (unsigned int)strtoul(argv[i + 3], NULL, 10) : 8;
		if (hid_mouse_smooth_move(fd, BTN_NONE, dx, dy, steps, ms) < 0)
			rc = 1;
	} else if (strcmp(cmd, "click") == 0) {
		uint8_t btn = hid_parse_mouse_button(i < argc ? argv[i] : "left");
		if (hid_mouse_report(fd, btn, 0, 0, 0) < 0)
			rc = 1;
		hid_msleep(25);
		if (hid_mouse_report(fd, BTN_NONE, 0, 0, 0) < 0)
			rc = 1;
	} else if (strcmp(cmd, "dblclick") == 0) {
		uint8_t btn = hid_parse_mouse_button(i < argc ? argv[i] : "left");
		for (int c = 0; c < 2 && rc == 0; c++) {
			if (hid_mouse_report(fd, btn, 0, 0, 0) < 0)
				rc = 1;
			hid_msleep(25);
			if (hid_mouse_report(fd, BTN_NONE, 0, 0, 0) < 0)
				rc = 1;
			if (c == 0)
				hid_msleep(70);
		}
	} else if (strcmp(cmd, "down") == 0) {
		uint8_t btn = hid_parse_mouse_button(i < argc ? argv[i] : "left");
		if (hid_mouse_report(fd, btn, 0, 0, 0) < 0)
			rc = 1;
	} else if (strcmp(cmd, "up") == 0) {
		if (hid_mouse_report(fd, BTN_NONE, 0, 0, 0) < 0)
			rc = 1;
	} else if (strcmp(cmd, "drag") == 0) {
		if (i + 1 >= argc) {
			fprintf(stderr, "Usage: drag <dx> <dy> [left|right|middle] [steps] [ms]\n");
			close(fd);
			return 1;
		}
		int dx = atoi(argv[i]);
		int dy = atoi(argv[i + 1]);
		uint8_t btn = hid_parse_mouse_button(i + 2 < argc ? argv[i + 2] : "left");
		int steps = (i + 3 < argc) ? atoi(argv[i + 3]) : 20;
		unsigned int ms = (i + 4 < argc) ? (unsigned int)strtoul(argv[i + 4], NULL, 10) : 10;
		if (hid_mouse_report(fd, btn, 0, 0, 0) < 0)
			rc = 1;
		hid_msleep(30);
		if (rc == 0 && hid_mouse_smooth_move(fd, btn, dx, dy, steps, ms) < 0)
			rc = 1;
		hid_msleep(20);
		if (rc == 0 && hid_mouse_report(fd, BTN_NONE, 0, 0, 0) < 0)
			rc = 1;
	} else if (strcmp(cmd, "scroll") == 0) {
		if (i >= argc) {
			fprintf(stderr, "Usage: scroll <delta>\n");
			close(fd);
			return 1;
		}
		int delta = atoi(argv[i]);
		if (hid_mouse_scroll_rel(fd, delta) < 0)
			rc = 1;
	} else {
		fprintf(stderr, "Unknown command: %s\n", cmd);
		usage(argv[0]);
		rc = 1;
	}

	close(fd);
	return rc;
}
