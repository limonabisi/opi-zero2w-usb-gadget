#ifndef OPI_HID_COMMON_H
#define OPI_HID_COMMON_H

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* USB HID Modifier Bitmasks */
#define MOD_NONE   0x00
#define MOD_LCTRL  0x01
#define MOD_LSHIFT 0x02
#define MOD_LALT   0x04
#define MOD_LGUI   0x08
#define MOD_RCTRL  0x10
#define MOD_RSHIFT 0x20
#define MOD_RALT   0x40 /* AltGr */
#define MOD_RGUI   0x80

/* USB HID Mouse Button Bitmasks */
#define BTN_NONE   0x00
#define BTN_LEFT   0x01
#define BTN_RIGHT  0x02
#define BTN_MIDDLE 0x04

typedef enum {
	LAYOUT_TR = 0,
	LAYOUT_US = 1
} hid_layout_t;

typedef struct {
	uint8_t mod;
	uint8_t key;
	uint8_t dead_space; /* 1 = follow dead key with Space to emit literal char */
} hid_stroke_t;

static inline void hid_msleep(unsigned int ms) {
	if (ms == 0)
		return;
	struct timespec req;
	req.tv_sec = (time_t)(ms / 1000U);
	req.tv_nsec = (long)((ms % 1000U) * 1000000UL);
	while (nanosleep(&req, &req) == -1 && errno == EINTR) {
		/* retry remaining time */
	}
}

static inline int hid_write_all(int fd, const uint8_t *buf, size_t len) {
	size_t off = 0;
	while (off < len) {
		ssize_t n = write(fd, buf + off, len - off);
		if (n < 0) {
			if (errno == EINTR)
				continue;
			return -1;
		}
		if (n == 0)
			return -1;
		off += (size_t)n;
	}
	return 0;
}

static inline int hid_kbd_raw(int fd, uint8_t mod, uint8_t key) {
	uint8_t report[8] = { mod, 0x00, key, 0x00, 0x00, 0x00, 0x00, 0x00 };
	return hid_write_all(fd, report, sizeof(report));
}

static inline int hid_kbd_release(int fd) {
	uint8_t report[8] = { 0 };
	return hid_write_all(fd, report, sizeof(report));
}

static inline int hid_kbd_tap(int fd, uint8_t mod, uint8_t key, unsigned int hold_ms, unsigned int gap_ms) {
	if (hid_kbd_raw(fd, mod, key) < 0)
		return -1;
	hid_msleep(hold_ms);
	if (hid_kbd_release(fd) < 0)
		return -1;
	hid_msleep(gap_ms);
	return 0;
}

static inline int hid_mouse_report(int fd, uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel) {
	uint8_t report[4] = {
		buttons,
		(uint8_t)dx,
		(uint8_t)dy,
		(uint8_t)wheel
	};
	return hid_write_all(fd, report, sizeof(report));
}

static inline int hid_mouse_move_rel(int fd, uint8_t buttons, int dx, int dy) {
	while (dx != 0 || dy != 0) {
		int sx = dx > 127 ? 127 : (dx < -127 ? -127 : dx);
		int sy = dy > 127 ? 127 : (dy < -127 ? -127 : dy);
		if (hid_mouse_report(fd, buttons, (int8_t)sx, (int8_t)sy, 0) < 0)
			return -1;
		dx -= sx;
		dy -= sy;
		if (dx != 0 || dy != 0)
			hid_msleep(4);
	}
	return 0;
}

static inline int hid_mouse_smooth_move(int fd, uint8_t buttons, int dx, int dy, int steps, unsigned int step_ms) {
	if (steps <= 1)
		return hid_mouse_move_rel(fd, buttons, dx, dy);
	int acc_x = 0;
	int acc_y = 0;
	for (int i = 1; i <= steps; i++) {
		int target_x = (dx * i) / steps;
		int target_y = (dy * i) / steps;
		int step_x = target_x - acc_x;
		int step_y = target_y - acc_y;
		acc_x = target_x;
		acc_y = target_y;
		if (step_x != 0 || step_y != 0) {
			if (hid_mouse_move_rel(fd, buttons, step_x, step_y) < 0)
				return -1;
		}
		hid_msleep(step_ms);
	}
	return 0;
}

static inline int hid_mouse_scroll_rel(int fd, int delta) {
	while (delta != 0) {
		int s = delta > 127 ? 127 : (delta < -127 ? -127 : delta);
		if (hid_mouse_report(fd, BTN_NONE, 0, 0, (int8_t)s) < 0)
			return -1;
		delta -= s;
		if (delta != 0)
			hid_msleep(8);
	}
	return 0;
}

static inline uint8_t hid_parse_mouse_button(const char *s) {
	if (!s || !*s)
		return BTN_LEFT;
	if (strcmp(s, "left") == 0 || strcmp(s, "LEFT") == 0 || strcmp(s, "l") == 0 || strcmp(s, "1") == 0)
		return BTN_LEFT;
	if (strcmp(s, "right") == 0 || strcmp(s, "RIGHT") == 0 || strcmp(s, "r") == 0 || strcmp(s, "2") == 0)
		return BTN_RIGHT;
	if (strcmp(s, "middle") == 0 || strcmp(s, "MIDDLE") == 0 || strcmp(s, "m") == 0 || strcmp(s, "3") == 0)
		return BTN_MIDDLE;
	return BTN_LEFT;
}

/* Decode one UTF-8 codepoint and advance pointer */
static inline uint32_t utf8_next(const char **p) {
	const unsigned char *s = (const unsigned char *)(*p);
	if (*s == 0)
		return 0;
	if (s[0] < 0x80) {
		*p += 1;
		return s[0];
	}
	if ((s[0] & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80) {
		uint32_t cp = ((uint32_t)(s[0] & 0x1F) << 6) | (uint32_t)(s[1] & 0x3F);
		*p += 2;
		return cp;
	}
	if ((s[0] & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
		uint32_t cp = ((uint32_t)(s[0] & 0x0F) << 12) |
		              ((uint32_t)(s[1] & 0x3F) << 6) |
		              (uint32_t)(s[2] & 0x3F);
		*p += 3;
		return cp;
	}
	if ((s[0] & 0xF8) == 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
		uint32_t cp = ((uint32_t)(s[0] & 0x07) << 18) |
		              ((uint32_t)(s[1] & 0x3F) << 12) |
		              ((uint32_t)(s[2] & 0x3F) << 6) |
		              (uint32_t)(s[3] & 0x3F);
		*p += 4;
		return cp;
	}
	*p += 1;
	return '?';
}

/* Map Unicode codepoint to USB HID keystroke for US layout */
static inline int hid_char_to_stroke_us(uint32_t cp, hid_stroke_t *out) {
	out->mod = MOD_NONE;
	out->key = 0;
	out->dead_space = 0;

	if (cp >= 'a' && cp <= 'z') {
		out->key = (uint8_t)(0x04 + (cp - 'a'));
		return 0;
	}
	if (cp >= 'A' && cp <= 'Z') {
		out->mod = MOD_LSHIFT;
		out->key = (uint8_t)(0x04 + (cp - 'A'));
		return 0;
	}
	if (cp >= '1' && cp <= '9') {
		out->key = (uint8_t)(0x1E + (cp - '1'));
		return 0;
	}
	switch (cp) {
		case '0':  out->key = 0x27; return 0;
		case '\n': out->key = 0x28; return 0;
		case '\t': out->key = 0x2B; return 0;
		case ' ':  out->key = 0x2C; return 0;
		case '-':  out->key = 0x2D; return 0;
		case '_':  out->mod = MOD_LSHIFT; out->key = 0x2D; return 0;
		case '=':  out->key = 0x2E; return 0;
		case '+':  out->mod = MOD_LSHIFT; out->key = 0x2E; return 0;
		case '[':  out->key = 0x2F; return 0;
		case '{':  out->mod = MOD_LSHIFT; out->key = 0x2F; return 0;
		case ']':  out->key = 0x30; return 0;
		case '}':  out->mod = MOD_LSHIFT; out->key = 0x30; return 0;
		case '\\': out->key = 0x31; return 0;
		case '|':  out->mod = MOD_LSHIFT; out->key = 0x31; return 0;
		case ';':  out->key = 0x33; return 0;
		case ':':  out->mod = MOD_LSHIFT; out->key = 0x33; return 0;
		case '\'': out->key = 0x34; return 0;
		case '"':  out->mod = MOD_LSHIFT; out->key = 0x34; return 0;
		case '`':  out->key = 0x35; return 0;
		case '~':  out->mod = MOD_LSHIFT; out->key = 0x35; return 0;
		case ',':  out->key = 0x36; return 0;
		case '<':  out->mod = MOD_LSHIFT; out->key = 0x36; return 0;
		case '.':  out->key = 0x37; return 0;
		case '>':  out->mod = MOD_LSHIFT; out->key = 0x37; return 0;
		case '/':  out->key = 0x38; return 0;
		case '?':  out->mod = MOD_LSHIFT; out->key = 0x38; return 0;
		case '!':  out->mod = MOD_LSHIFT; out->key = 0x1E; return 0;
		case '@':  out->mod = MOD_LSHIFT; out->key = 0x1F; return 0;
		case '#':  out->mod = MOD_LSHIFT; out->key = 0x20; return 0;
		case '$':  out->mod = MOD_LSHIFT; out->key = 0x21; return 0;
		case '%':  out->mod = MOD_LSHIFT; out->key = 0x22; return 0;
		case '^':  out->mod = MOD_LSHIFT; out->key = 0x23; return 0;
		case '&':  out->mod = MOD_LSHIFT; out->key = 0x24; return 0;
		case '*':  out->mod = MOD_LSHIFT; out->key = 0x25; return 0;
		case '(':  out->mod = MOD_LSHIFT; out->key = 0x26; return 0;
		case ')':  out->mod = MOD_LSHIFT; out->key = 0x27; return 0;
		default:   return -1;
	}
}

/* Map Unicode codepoint to USB HID keystroke for Turkish Q (ISO 105-key / Windows kbdtrq) */
static inline int hid_char_to_stroke_tr(uint32_t cp, hid_stroke_t *out) {
	out->mod = MOD_NONE;
	out->key = 0;
	out->dead_space = 0;

	/* Turkish Q special: lowercase 'i' is on 0x34 (US quote), uppercase 'I' is Shift+0x0C */
	if (cp == 'i') {
		out->key = 0x34;
		return 0;
	}
	if (cp == 'I') {
		out->mod = MOD_LSHIFT;
		out->key = 0x0C;
		return 0;
	}
	if (cp >= 'a' && cp <= 'z') {
		out->key = (uint8_t)(0x04 + (cp - 'a'));
		return 0;
	}
	if (cp >= 'A' && cp <= 'Z') {
		out->mod = MOD_LSHIFT;
		out->key = (uint8_t)(0x04 + (cp - 'A'));
		return 0;
	}
	if (cp >= '1' && cp <= '9') {
		out->key = (uint8_t)(0x1E + (cp - '1'));
		return 0;
	}
	switch (cp) {
		case '0':    out->key = 0x27; return 0;
		case '\n':   out->key = 0x28; return 0;
		case '\t':   out->key = 0x2B; return 0;
		case ' ':    out->key = 0x2C; return 0;

		/* Turkish UTF-8 letters */
		case 0x0131: /* ı */ out->key = 0x0C; return 0;
		case 0x0130: /* İ */ out->mod = MOD_LSHIFT; out->key = 0x34; return 0;
		case 0x011F: /* ğ */ out->key = 0x2F; return 0;
		case 0x011E: /* Ğ */ out->mod = MOD_LSHIFT; out->key = 0x2F; return 0;
		case 0x00FC: /* ü */ out->key = 0x30; return 0;
		case 0x00DC: /* Ü */ out->mod = MOD_LSHIFT; out->key = 0x30; return 0;
		case 0x015F: /* ş */ out->key = 0x33; return 0;
		case 0x015E: /* Ş */ out->mod = MOD_LSHIFT; out->key = 0x33; return 0;
		case 0x00F6: /* ö */ out->key = 0x36; return 0;
		case 0x00D6: /* Ö */ out->mod = MOD_LSHIFT; out->key = 0x36; return 0;
		case 0x00E7: /* ç */ out->key = 0x37; return 0;
		case 0x00C7: /* Ç */ out->mod = MOD_LSHIFT; out->key = 0x37; return 0;
		case 0x00E9: /* é */ out->mod = MOD_LSHIFT; out->key = 0x35; return 0;

		/* Punctuation & symbols on Turkish Q */
		case '"':    out->key = 0x35; return 0;
		case '!':    out->mod = MOD_LSHIFT; out->key = 0x1E; return 0;
		case '\'':   out->mod = MOD_LSHIFT; out->key = 0x1F; return 0;
		case '^':    out->mod = MOD_LSHIFT; out->key = 0x20; out->dead_space = 1; return 0;
		case '+':    out->mod = MOD_LSHIFT; out->key = 0x21; return 0;
		case '%':    out->mod = MOD_LSHIFT; out->key = 0x22; return 0;
		case '&':    out->mod = MOD_LSHIFT; out->key = 0x23; return 0;
		case '/':    out->mod = MOD_LSHIFT; out->key = 0x24; return 0;
		case '(':    out->mod = MOD_LSHIFT; out->key = 0x25; return 0;
		case ')':    out->mod = MOD_LSHIFT; out->key = 0x26; return 0;
		case '=':    out->mod = MOD_LSHIFT; out->key = 0x27; return 0;
		case '*':    out->key = 0x2D; return 0;
		case '?':    out->mod = MOD_LSHIFT; out->key = 0x2D; return 0;
		case '-':    out->key = 0x2E; return 0;
		case '_':    out->mod = MOD_LSHIFT; out->key = 0x2E; return 0;
		case ',':    out->key = 0x31; return 0;
		case ';':    out->mod = MOD_LSHIFT; out->key = 0x31; return 0;
		case '.':    out->key = 0x38; return 0;
		case ':':    out->mod = MOD_LSHIFT; out->key = 0x38; return 0;
		case '<':    out->key = 0x64; return 0;
		case '>':    out->mod = MOD_LSHIFT; out->key = 0x64; return 0;

		/* AltGr symbols on Turkish Q */
		case '@':    out->mod = MOD_RALT; out->key = 0x14; return 0; /* AltGr + q */
		case '#':    out->mod = MOD_RALT; out->key = 0x20; return 0; /* AltGr + 3 */
		case '$':    out->mod = MOD_RALT; out->key = 0x21; return 0; /* AltGr + 4 */
		case '{':    out->mod = MOD_RALT; out->key = 0x24; return 0; /* AltGr + 7 */
		case '[':    out->mod = MOD_RALT; out->key = 0x25; return 0; /* AltGr + 8 */
		case ']':    out->mod = MOD_RALT; out->key = 0x26; return 0; /* AltGr + 9 */
		case '}':    out->mod = MOD_RALT; out->key = 0x27; return 0; /* AltGr + 0 */
		case '\\':   out->mod = MOD_RALT; out->key = 0x2D; return 0; /* AltGr + * */
		case '|':    out->mod = MOD_RALT; out->key = 0x2E; return 0; /* AltGr + - */
		case '~':    out->mod = MOD_RALT; out->key = 0x30; out->dead_space = 1; return 0; /* AltGr + ü */
		case '`':    out->mod = MOD_RALT; out->key = 0x31; out->dead_space = 1; return 0; /* AltGr + , */

		default:     return -1;
	}
}

static inline int hid_char_to_stroke(uint32_t cp, hid_layout_t layout, hid_stroke_t *out) {
	return (layout == LAYOUT_TR) ? hid_char_to_stroke_tr(cp, out) : hid_char_to_stroke_us(cp, out);
}

static inline int hid_type_string(int fd, const char *str, hid_layout_t layout, unsigned int delay_ms) {
	const char *p = str;
	while (*p) {
		uint32_t cp = utf8_next(&p);
		if (cp == '\r')
			continue;
		hid_stroke_t st;
		if (hid_char_to_stroke(cp, layout, &st) == 0 && st.key != 0) {
			if (hid_kbd_tap(fd, st.mod, st.key, 6, delay_ms) < 0)
				return -1;
			if (st.dead_space) {
				if (hid_kbd_tap(fd, MOD_NONE, 0x2C, 6, delay_ms) < 0)
					return -1;
			}
		}
	}
	return 0;
}

static inline int strcasecmp_ascii(const char *a, const char *b) {
	while (*a && *b) {
		int ca = tolower((unsigned char)*a);
		int cb = tolower((unsigned char)*b);
		if (ca != cb)
			return ca - cb;
		a++;
		b++;
	}
	return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

static inline int strncasecmp_ascii(const char *a, const char *b, size_t n) {
	for (size_t i = 0; i < n; i++) {
		int ca = tolower((unsigned char)a[i]);
		int cb = tolower((unsigned char)b[i]);
		if (ca != cb || ca == 0)
			return ca - cb;
	}
	return 0;
}

/* Parse a single key or modifier name (case-insensitive) */
static inline int hid_parse_token(const char *tok, hid_layout_t layout, uint8_t *mod_out, uint8_t *key_out) {
	if (!tok || !*tok)
		return -1;

	/* Modifiers */
	if (strcasecmp_ascii(tok, "CTRL") == 0 || strcasecmp_ascii(tok, "CONTROL") == 0 || strcasecmp_ascii(tok, "LCTRL") == 0) {
		*mod_out |= MOD_LCTRL; return 0;
	}
	if (strcasecmp_ascii(tok, "RCTRL") == 0) { *mod_out |= MOD_RCTRL; return 0; }
	if (strcasecmp_ascii(tok, "SHIFT") == 0 || strcasecmp_ascii(tok, "LSHIFT") == 0) { *mod_out |= MOD_LSHIFT; return 0; }
	if (strcasecmp_ascii(tok, "RSHIFT") == 0) { *mod_out |= MOD_RSHIFT; return 0; }
	if (strcasecmp_ascii(tok, "ALT") == 0 || strcasecmp_ascii(tok, "LALT") == 0) { *mod_out |= MOD_LALT; return 0; }
	if (strcasecmp_ascii(tok, "RALT") == 0 || strcasecmp_ascii(tok, "ALTGR") == 0) { *mod_out |= MOD_RALT; return 0; }
	if (strcasecmp_ascii(tok, "GUI") == 0 || strcasecmp_ascii(tok, "WIN") == 0 ||
	    strcasecmp_ascii(tok, "WINDOWS") == 0 || strcasecmp_ascii(tok, "SUPER") == 0 ||
	    strcasecmp_ascii(tok, "META") == 0 || strcasecmp_ascii(tok, "CMD") == 0 ||
	    strcasecmp_ascii(tok, "COMMAND") == 0 || strcasecmp_ascii(tok, "LGUI") == 0) {
		*mod_out |= MOD_LGUI; return 0;
	}
	if (strcasecmp_ascii(tok, "RGUI") == 0) { *mod_out |= MOD_RGUI; return 0; }

	/* Named keys */
	if (strcasecmp_ascii(tok, "ENTER") == 0 || strcasecmp_ascii(tok, "RETURN") == 0) { *key_out = 0x28; return 0; }
	if (strcasecmp_ascii(tok, "ESC") == 0 || strcasecmp_ascii(tok, "ESCAPE") == 0) { *key_out = 0x29; return 0; }
	if (strcasecmp_ascii(tok, "BACKSPACE") == 0 || strcasecmp_ascii(tok, "BKSP") == 0) { *key_out = 0x2A; return 0; }
	if (strcasecmp_ascii(tok, "TAB") == 0) { *key_out = 0x2B; return 0; }
	if (strcasecmp_ascii(tok, "SPACE") == 0) { *key_out = 0x2C; return 0; }
	if (strcasecmp_ascii(tok, "CAPSLOCK") == 0) { *key_out = 0x39; return 0; }
	if (strcasecmp_ascii(tok, "PRINTSCREEN") == 0 || strcasecmp_ascii(tok, "PRTSCN") == 0) { *key_out = 0x46; return 0; }
	if (strcasecmp_ascii(tok, "SCROLLLOCK") == 0) { *key_out = 0x47; return 0; }
	if (strcasecmp_ascii(tok, "PAUSE") == 0 || strcasecmp_ascii(tok, "BREAK") == 0) { *key_out = 0x48; return 0; }
	if (strcasecmp_ascii(tok, "INSERT") == 0 || strcasecmp_ascii(tok, "INS") == 0) { *key_out = 0x49; return 0; }
	if (strcasecmp_ascii(tok, "HOME") == 0) { *key_out = 0x4A; return 0; }
	if (strcasecmp_ascii(tok, "PAGEUP") == 0 || strcasecmp_ascii(tok, "PGUP") == 0) { *key_out = 0x4B; return 0; }
	if (strcasecmp_ascii(tok, "DELETE") == 0 || strcasecmp_ascii(tok, "DEL") == 0) { *key_out = 0x4C; return 0; }
	if (strcasecmp_ascii(tok, "END") == 0) { *key_out = 0x4D; return 0; }
	if (strcasecmp_ascii(tok, "PAGEDOWN") == 0 || strcasecmp_ascii(tok, "PGDN") == 0) { *key_out = 0x4E; return 0; }
	if (strcasecmp_ascii(tok, "RIGHT") == 0 || strcasecmp_ascii(tok, "RIGHTARROW") == 0) { *key_out = 0x4F; return 0; }
	if (strcasecmp_ascii(tok, "LEFT") == 0 || strcasecmp_ascii(tok, "LEFTARROW") == 0) { *key_out = 0x50; return 0; }
	if (strcasecmp_ascii(tok, "DOWN") == 0 || strcasecmp_ascii(tok, "DOWNARROW") == 0) { *key_out = 0x51; return 0; }
	if (strcasecmp_ascii(tok, "UP") == 0 || strcasecmp_ascii(tok, "UPARROW") == 0) { *key_out = 0x52; return 0; }
	if (strcasecmp_ascii(tok, "MENU") == 0 || strcasecmp_ascii(tok, "APP") == 0) { *key_out = 0x65; return 0; }

	/* Function keys F1..F12 */
	if ((tok[0] == 'F' || tok[0] == 'f') && isdigit((unsigned char)tok[1])) {
		int fn = atoi(tok + 1);
		if (fn >= 1 && fn <= 12) {
			*key_out = (uint8_t)(0x3A + (fn - 1));
			return 0;
		}
	}

	/* Single ASCII character */
	if (tok[1] == '\0') {
		unsigned char c = (unsigned char)tok[0];
		if (c == 'i' || c == 'I') {
			*key_out = (layout == LAYOUT_TR) ? 0x34 : 0x0C;
			return 0;
		}
		if (isalpha(c)) {
			*key_out = (uint8_t)(0x04 + (tolower(c) - 'a'));
			return 0;
		}
		if (c >= '1' && c <= '9') {
			*key_out = (uint8_t)(0x1E + (c - '1'));
			return 0;
		}
		if (c == '0') {
			*key_out = 0x27;
			return 0;
		}
		hid_stroke_t st;
		if (hid_char_to_stroke(c, layout, &st) == 0 && st.key != 0) {
			*mod_out |= st.mod;
			*key_out = st.key;
			return 0;
		}
	}

	return -1;
}

/* Parse combo string like "CTRL+ALT+DEL", "GUI+r", or "CTRL-SHIFT-ESC" */
static inline int hid_parse_combo(const char *combo, hid_layout_t layout, uint8_t *mod_out, uint8_t *key_out) {
	*mod_out = MOD_NONE;
	*key_out = 0;

	char buf[128];
	size_t len = strlen(combo);
	if (len == 0 || len >= sizeof(buf))
		return -1;
	memcpy(buf, combo, len + 1);

	char *p = buf;
	while (*p) {
		while (*p == '+' || *p == '-' || *p == ' ')
			p++;
		if (!*p)
			break;
		char *start = p;
		while (*p && *p != '+' && *p != '-' && *p != ' ')
			p++;
		if (*p)
			*p++ = '\0';
		if (hid_parse_token(start, layout, mod_out, key_out) < 0)
			return -1;
	}
	return (*mod_out != 0 || *key_out != 0) ? 0 : -1;
}

#endif /* OPI_HID_COMMON_H */
