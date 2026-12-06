#!/bin/sh
# ==============================================================================
# /etc/gadget/autorun.sh
# Runs automatically right after the host PC finishes USB enumeration!
#
# By default:
#   - If /tmp/payload.txt was preloaded from the FAT32 USB drive (AUTORUN_FROM_DISK=1),
#     runs it with the native C `hid-ducky` engine (supports Turkish Q & US layouts + Mouse).
#   - You can also add your own `hid-kbd` / `hid-mouse` shell commands directly below.
# ==============================================================================

set -u

[ -r /etc/gadget/gadget.conf ] && . /etc/gadget/gadget.conf
KEYMAP="${KEYMAP:-tr}"

echo "[autorun] Started at $(cat /proc/uptime | cut -d' ' -f1)s uptime (layout=${KEYMAP})"

if [ -f /tmp/payload.txt ]; then
	echo "[autorun] Executing /tmp/payload.txt via hid-ducky..."
	/usr/bin/hid-ducky --layout "${KEYMAP}" /tmp/payload.txt
	echo "[autorun] payload.txt completed (exit=$?)"
fi

# ------------------------------------------------------------------------------
# Ornek yerel komutlar (isterseniz # isaretini kaldirip burada kullanabilirsiniz):
# ------------------------------------------------------------------------------
# /usr/bin/hid-kbd --layout tr combo GUI+r
# usleep 400000
# /usr/bin/hid-kbd --layout tr textln "notepad"
# usleep 600000
# /usr/bin/hid-kbd --layout tr textln "Orange Pi Zero 2W hazir!"
# /usr/bin/hid-mouse smooth 150 80 15 10
# /usr/bin/hid-mouse click left
