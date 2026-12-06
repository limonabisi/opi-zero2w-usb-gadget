CC ?= gcc
WARN_FLAGS = -Wall -Wextra -Werror -std=c11 -D_POSIX_C_SOURCE=200809L
ALL_CFLAGS = $(WARN_FLAGS) -O2 $(CFLAGS)

TARGETS = hid-kbd hid-mouse hid-ducky

.PHONY: all clean

all: $(TARGETS)

hid-kbd: hid-kbd.c hid_common.h
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ hid-kbd.c

hid-mouse: hid-mouse.c hid_common.h
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ hid-mouse.c

hid-ducky: hid-ducky.c hid_common.h
	$(CC) $(ALL_CFLAGS) $(LDFLAGS) -o $@ hid-ducky.c

clean:
	rm -f $(TARGETS)
