#include "hid_common.h"

static void usage(const char *prog) {
	fprintf(stderr,
		"Usage: %s [options] <command> [args...]\n"
		"\n"
		"Options:\n"
		"  --dev <path>       HID keyboard device (default: /dev/hidg0)\n"
		"  --layout <tr|us>   Keyboard layout (default: tr)\n"
		"  --delay <ms>       Delay between keystrokes in ms (default: 8)\n"
		"\n"
		"Commands:\n"
		"  text <string>      Type UTF-8 text (supports Turkish Q & US layouts)\n"
		"  textln <string>    Type UTF-8 text followed by Enter\n"
		"  key <name>         Tap a single named key (ENTER, TAB, ESC, F1..F12, UP...)\n"
		"  combo <keys>       Tap key combination (e.g. GUI+r, CTRL+ALT+DEL, ALT+F4)\n"
		"  raw <mod> <key>    Send raw hex HID modifier and usage ID (e.g. 0x08 0x15)\n"
		"  release            Release all pressed keys\n",
		prog);
}

int main(int argc, char **argv) {
	const char *dev = "/dev/hidg0";
	hid_layout_t layout = LAYOUT_TR;
	unsigned int delay_ms = 8;

	int i = 1;
	while (i < argc && strncmp(argv[i], "--", 2) == 0) {
		if (strcmp(argv[i], "--dev") == 0 && i + 1 < argc) {
			dev = argv[++i];
		} else if (strcmp(argv[i], "--layout") == 0 && i + 1 < argc) {
			const char *l = argv[++i];
			if (strcasecmp_ascii(l, "tr") == 0)
				layout = LAYOUT_TR;
			else if (strcasecmp_ascii(l, "us") == 0)
				layout = LAYOUT_US;
			else {
				fprintf(stderr, "Unknown layout: %s (expected tr or us)\n", l);
				return 1;
			}
		} else if (strcmp(argv[i], "--delay") == 0 && i + 1 < argc) {
			delay_ms = (unsigned int)strtoul(argv[++i], NULL, 10);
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
	if (strcmp(cmd, "text") == 0 || strcmp(cmd, "textln") == 0) {
		if (i >= argc) {
			fprintf(stderr, "Missing text argument\n");
			close(fd);
			return 1;
		}
		for (int a = i; a < argc; a++) {
			if (a > i) {
				if (hid_kbd_tap(fd, MOD_NONE, 0x2C, 6, delay_ms) < 0) {
					rc = 1;
					break;
				}
			}
			if (hid_type_string(fd, argv[a], layout, delay_ms) < 0) {
				rc = 1;
				break;
			}
		}
		if (rc == 0 && strcmp(cmd, "textln") == 0) {
			if (hid_kbd_tap(fd, MOD_NONE, 0x28, 6, delay_ms) < 0)
				rc = 1;
		}
	} else if (strcmp(cmd, "key") == 0 || strcmp(cmd, "combo") == 0) {
		if (i >= argc) {
			fprintf(stderr, "Missing key/combo argument\n");
			close(fd);
			return 1;
		}
		uint8_t mod = 0, key = 0;
		if (hid_parse_combo(argv[i], layout, &mod, &key) < 0) {
			fprintf(stderr, "Invalid key/combo: %s\n", argv[i]);
			close(fd);
			return 1;
		}
		if (hid_kbd_tap(fd, mod, key, 15, delay_ms) < 0)
			rc = 1;
	} else if (strcmp(cmd, "raw") == 0) {
		if (i + 1 >= argc) {
			fprintf(stderr, "Usage: raw <mod_hex> <key_hex>\n");
			close(fd);
			return 1;
		}
		uint8_t mod = (uint8_t)strtoul(argv[i], NULL, 0);
		uint8_t key = (uint8_t)strtoul(argv[i + 1], NULL, 0);
		if (hid_kbd_tap(fd, mod, key, 15, delay_ms) < 0)
			rc = 1;
	} else if (strcmp(cmd, "release") == 0) {
		if (hid_kbd_release(fd) < 0)
			rc = 1;
	} else {
		fprintf(stderr, "Unknown command: %s\n", cmd);
		usage(argv[0]);
		rc = 1;
	}

	close(fd);
	return rc;
}
