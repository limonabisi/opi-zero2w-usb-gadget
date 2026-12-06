#include "hid_common.h"

typedef struct {
	int kbd_fd;
	int mouse_fd;
	hid_layout_t layout;
	unsigned int default_delay_ms;
	unsigned int key_delay_ms;
} ducky_ctx_t;

static void usage(const char *prog) {
	fprintf(stderr,
		"Usage: %s [options] <script_file | ->\n"
		"\n"
		"Options:\n"
		"  --kbd <path>       HID keyboard device (default: /dev/hidg0)\n"
		"  --mouse <path>     HID mouse device (default: /dev/hidg1)\n"
		"  --layout <tr|us>   Initial keyboard layout (default: tr)\n",
		prog);
}

static void trim_line(char *line) {
	size_t n = strlen(line);
	while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r'))
		line[--n] = '\0';
}

static char *skip_ws(char *s) {
	while (*s == ' ' || *s == '\t')
		s++;
	return s;
}

static int exec_line(ducky_ctx_t *ctx, const char *raw_line) {
	char line[2048];
	size_t len = strlen(raw_line);
	if (len >= sizeof(line))
		len = sizeof(line) - 1;
	memcpy(line, raw_line, len);
	line[len] = '\0';

	char *p = skip_ws(line);
	if (*p == '\0' || *p == '#')
		return 0;

	/* Split command word and remainder */
	char *cmd = p;
	while (*p && *p != ' ' && *p != '\t')
		p++;
	char *arg = NULL;
	if (*p) {
		*p++ = '\0';
		arg = skip_ws(p);
	} else {
		arg = p;
	}

	if (strcasecmp_ascii(cmd, "REM") == 0) {
		return 0;
	}
	if (strcasecmp_ascii(cmd, "LAYOUT") == 0) {
		if (strcasecmp_ascii(arg, "tr") == 0)
			ctx->layout = LAYOUT_TR;
		else if (strcasecmp_ascii(arg, "us") == 0)
			ctx->layout = LAYOUT_US;
		else
			fprintf(stderr, "[hid-ducky] Unknown layout '%s'\n", arg);
		return 0;
	}
	if (strcasecmp_ascii(cmd, "DEFAULT_DELAY") == 0 || strcasecmp_ascii(cmd, "DEFAULTDELAY") == 0) {
		ctx->default_delay_ms = (unsigned int)strtoul(arg, NULL, 10);
		return 0;
	}
	if (strcasecmp_ascii(cmd, "KEY_DELAY") == 0) {
		ctx->key_delay_ms = (unsigned int)strtoul(arg, NULL, 10);
		return 0;
	}
	if (strcasecmp_ascii(cmd, "DELAY") == 0) {
		hid_msleep((unsigned int)strtoul(arg, NULL, 10));
		return 0;
	}
	if (strcasecmp_ascii(cmd, "STRING") == 0) {
		return hid_type_string(ctx->kbd_fd, arg, ctx->layout, ctx->key_delay_ms);
	}
	if (strcasecmp_ascii(cmd, "STRINGLN") == 0) {
		if (hid_type_string(ctx->kbd_fd, arg, ctx->layout, ctx->key_delay_ms) < 0)
			return -1;
		return hid_kbd_tap(ctx->kbd_fd, MOD_NONE, 0x28, 6, ctx->key_delay_ms);
	}

	/* Mouse commands */
	if (strcasecmp_ascii(cmd, "MOUSE_MOVE") == 0) {
		int dx = 0, dy = 0;
		if (sscanf(arg, "%d %d", &dx, &dy) == 2)
			return hid_mouse_move_rel(ctx->mouse_fd, BTN_NONE, dx, dy);
		return 0;
	}
	if (strcasecmp_ascii(cmd, "MOUSE_SMOOTH") == 0) {
		int dx = 0, dy = 0, steps = 15;
		unsigned int ms = 8;
		int n = sscanf(arg, "%d %d %d %u", &dx, &dy, &steps, &ms);
		if (n >= 2)
			return hid_mouse_smooth_move(ctx->mouse_fd, BTN_NONE, dx, dy, steps, ms);
		return 0;
	}
	if (strcasecmp_ascii(cmd, "MOUSE_CLICK") == 0) {
		uint8_t btn = hid_parse_mouse_button(*arg ? arg : "left");
		if (hid_mouse_report(ctx->mouse_fd, btn, 0, 0, 0) < 0)
			return -1;
		hid_msleep(25);
		return hid_mouse_report(ctx->mouse_fd, BTN_NONE, 0, 0, 0);
	}
	if (strcasecmp_ascii(cmd, "MOUSE_RCLICK") == 0) {
		if (hid_mouse_report(ctx->mouse_fd, BTN_RIGHT, 0, 0, 0) < 0)
			return -1;
		hid_msleep(25);
		return hid_mouse_report(ctx->mouse_fd, BTN_NONE, 0, 0, 0);
	}
	if (strcasecmp_ascii(cmd, "MOUSE_MCLICK") == 0) {
		if (hid_mouse_report(ctx->mouse_fd, BTN_MIDDLE, 0, 0, 0) < 0)
			return -1;
		hid_msleep(25);
		return hid_mouse_report(ctx->mouse_fd, BTN_NONE, 0, 0, 0);
	}
	if (strcasecmp_ascii(cmd, "MOUSE_DBLCLICK") == 0) {
		uint8_t btn = hid_parse_mouse_button(*arg ? arg : "left");
		for (int c = 0; c < 2; c++) {
			if (hid_mouse_report(ctx->mouse_fd, btn, 0, 0, 0) < 0)
				return -1;
			hid_msleep(25);
			if (hid_mouse_report(ctx->mouse_fd, BTN_NONE, 0, 0, 0) < 0)
				return -1;
			if (c == 0)
				hid_msleep(70);
		}
		return 0;
	}
	if (strcasecmp_ascii(cmd, "MOUSE_DOWN") == 0) {
		uint8_t btn = hid_parse_mouse_button(*arg ? arg : "left");
		return hid_mouse_report(ctx->mouse_fd, btn, 0, 0, 0);
	}
	if (strcasecmp_ascii(cmd, "MOUSE_UP") == 0) {
		return hid_mouse_report(ctx->mouse_fd, BTN_NONE, 0, 0, 0);
	}
	if (strcasecmp_ascii(cmd, "MOUSE_DRAG") == 0) {
		int dx = 0, dy = 0, steps = 20;
		unsigned int ms = 10;
		char btn_s[16] = "left";
		int n = sscanf(arg, "%d %d %15s %d %u", &dx, &dy, btn_s, &steps, &ms);
		if (n >= 2) {
			uint8_t btn = hid_parse_mouse_button(btn_s);
			if (hid_mouse_report(ctx->mouse_fd, btn, 0, 0, 0) < 0)
				return -1;
			hid_msleep(30);
			if (hid_mouse_smooth_move(ctx->mouse_fd, btn, dx, dy, steps, ms) < 0)
				return -1;
			hid_msleep(20);
			return hid_mouse_report(ctx->mouse_fd, BTN_NONE, 0, 0, 0);
		}
		return 0;
	}
	if (strcasecmp_ascii(cmd, "MOUSE_SCROLL") == 0) {
		int delta = atoi(arg);
		return hid_mouse_scroll_rel(ctx->mouse_fd, delta);
	}

	/* Otherwise treat entire line as key or modifier combo (e.g. "GUI r", "CTRL-ALT DELETE", "ENTER") */
	char combo[128];
	if (*arg)
		snprintf(combo, sizeof(combo), "%.60s %.60s", cmd, arg);
	else
		snprintf(combo, sizeof(combo), "%.120s", cmd);

	uint8_t mod = 0, key = 0;
	if (hid_parse_combo(combo, ctx->layout, &mod, &key) == 0) {
		return hid_kbd_tap(ctx->kbd_fd, mod, key, 15, ctx->key_delay_ms);
	}

	fprintf(stderr, "[hid-ducky] Ignored unrecognized line: %s\n", raw_line);
	return 0;
}

int main(int argc, char **argv) {
	const char *kbd_dev = "/dev/hidg0";
	const char *mouse_dev = "/dev/hidg1";
	hid_layout_t layout = LAYOUT_TR;

	int i = 1;
	while (i < argc && strncmp(argv[i], "--", 2) == 0) {
		if (strcmp(argv[i], "--kbd") == 0 && i + 1 < argc) {
			kbd_dev = argv[++i];
		} else if (strcmp(argv[i], "--mouse") == 0 && i + 1 < argc) {
			mouse_dev = argv[++i];
		} else if (strcmp(argv[i], "--layout") == 0 && i + 1 < argc) {
			const char *l = argv[++i];
			if (strcasecmp_ascii(l, "tr") == 0)
				layout = LAYOUT_TR;
			else if (strcasecmp_ascii(l, "us") == 0)
				layout = LAYOUT_US;
			else {
				fprintf(stderr, "Unknown layout: %s\n", l);
				return 1;
			}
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

	FILE *fp = (strcmp(argv[i], "-") == 0) ? stdin : fopen(argv[i], "r");
	if (!fp) {
		perror(argv[i]);
		return 1;
	}

	ducky_ctx_t ctx;
	ctx.kbd_fd = open(kbd_dev, O_WRONLY);
	if (ctx.kbd_fd < 0) {
		perror(kbd_dev);
		if (fp != stdin)
			fclose(fp);
		return 1;
	}
	ctx.mouse_fd = open(mouse_dev, O_WRONLY);
	if (ctx.mouse_fd < 0) {
		perror(mouse_dev);
		close(ctx.kbd_fd);
		if (fp != stdin)
			fclose(fp);
		return 1;
	}
	ctx.layout = layout;
	ctx.default_delay_ms = 20;
	ctx.key_delay_ms = 8;

	char line[2048];
	char prev_line[2048] = { 0 };
	int rc = 0;

	while (fgets(line, sizeof(line), fp)) {
		trim_line(line);
		char *p = skip_ws(line);
		if (*p == '\0' || *p == '#' || strncasecmp_ascii(p, "REM ", 4) == 0 || strcasecmp_ascii(p, "REM") == 0)
			continue;

		if (strncasecmp_ascii(p, "REPEAT ", 7) == 0) {
			int count = atoi(p + 7);
			for (int r = 0; r < count && prev_line[0] != '\0'; r++) {
				if (exec_line(&ctx, prev_line) < 0) {
					rc = 1;
					break;
				}
				if (ctx.default_delay_ms > 0)
					hid_msleep(ctx.default_delay_ms);
			}
			if (rc != 0)
				break;
			continue;
		}

		if (exec_line(&ctx, p) < 0) {
			rc = 1;
			break;
		}
		{
			size_t plen = strlen(p);
			if (plen >= sizeof(prev_line))
				plen = sizeof(prev_line) - 1;
			memcpy(prev_line, p, plen);
			prev_line[plen] = '\0';
		}

		if (ctx.default_delay_ms > 0)
			hid_msleep(ctx.default_delay_ms);
	}

	/* Ensure all keys & mouse buttons are cleanly released on exit */
	(void)hid_kbd_release(ctx.kbd_fd);
	(void)hid_mouse_report(ctx.mouse_fd, BTN_NONE, 0, 0, 0);

	close(ctx.kbd_fd);
	close(ctx.mouse_fd);
	if (fp != stdin)
		fclose(fp);
	return rc;
}
