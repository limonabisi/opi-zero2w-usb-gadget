#!/bin/sh
set -eu

TARGET_DIR="$1"
BOARD_DIR="$(dirname "$0")"
DTB_NAME="sun50i-h618-orangepi-zero2w.dtb"
if [ -f "${BINARIES_DIR}/allwinner/${DTB_NAME}" ]; then
	DTB_PATH="${BINARIES_DIR}/allwinner/${DTB_NAME}"
elif [ -f "${BINARIES_DIR}/${DTB_NAME}" ]; then
	DTB_PATH="${BINARIES_DIR}/${DTB_NAME}"
else
	echo "[post-build] ERROR: Expected DTB ${DTB_NAME} not found under ${BINARIES_DIR}" >&2
	find "${BINARIES_DIR}" -maxdepth 3 -name '*.dtb' >&2 || true
	exit 1
fi
FDTPUT="${HOST_DIR}/bin/fdtput"
FDTGET="${HOST_DIR}/bin/fdtget"

echo "[post-build] Preparing Orange Pi Zero 2W fast USB gadget boot artifacts (DTB=${DTB_PATH})..."

if [ ! -x "${FDTPUT}" ] || [ ! -x "${FDTGET}" ]; then
	echo "[post-build] ERROR: host-dtc (fdtput/fdtget) missing in ${HOST_DIR}/bin" >&2
	exit 1
fi

# Verify H616/H618 MUSB OTG node (/soc/usb@5100000) and USB PHY (/soc/phy@5100400)
if "${FDTGET}" "${DTB_PATH}" /soc/usb@5100000 compatible >/dev/null 2>&1; then
	"${FDTPUT}" -t s "${DTB_PATH}" /soc/usb@5100000 dr_mode peripheral
	"${FDTPUT}" -t s "${DTB_PATH}" /soc/usb@5100000 status okay
	if "${FDTGET}" "${DTB_PATH}" /soc/phy@5100400 compatible >/dev/null 2>&1; then
		"${FDTPUT}" -t s "${DTB_PATH}" /soc/phy@5100400 status okay
	fi
	# Ensure USB0 host controllers (ehci0/ohci0) do not contend with MUSB peripheral mode
	for host_node in /soc/usb@5101000 /soc/usb@5101400; do
		if "${FDTGET}" "${DTB_PATH}" "${host_node}" compatible >/dev/null 2>&1; then
			"${FDTPUT}" -t s "${DTB_PATH}" "${host_node}" status disabled
		fi
	done
	DR_MODE="$("${FDTGET}" "${DTB_PATH}" /soc/usb@5100000 dr_mode)"
	STATUS="$("${FDTGET}" "${DTB_PATH}" /soc/usb@5100000 status)"
	echo "[post-build] Verified /soc/usb@5100000: dr_mode=${DR_MODE}, status=${STATUS}"
else
	echo "[post-build] ERROR: /soc/usb@5100000 not found in ${DTB_PATH}" >&2
	exit 1
fi

# 2. Install kernel, patched DTB, and extlinux.conf into /boot on rootfs
install -d -m 0755 "${TARGET_DIR}/boot/extlinux"
install -m 0644 "${BINARIES_DIR}/Image" "${TARGET_DIR}/boot/Image"
install -m 0644 "${DTB_PATH}" "${TARGET_DIR}/boot/${DTB_NAME}"
install -m 0644 "${BOARD_DIR}/extlinux.conf" "${TARGET_DIR}/boot/extlinux/extlinux.conf"

# 3. Strip slow stock init scripts so USB gadget comes up first (~2-3s boot)
for slow_init in \
	S01syslogd S02klogd S02sysctl S20seedrng S20urandom \
	S40network S49ntp S50dropbear S50sshd; do
	rm -f "${TARGET_DIR}/etc/init.d/${slow_init}"
done

# 4. Ensure overlay scripts and helper tools have executable permissions (even if checked out on Windows)
chmod 0755 \
	"${TARGET_DIR}/etc/init.d/rcS" \
	"${TARGET_DIR}/etc/init.d/S01usb-gadget" \
	"${TARGET_DIR}/etc/gadget/autorun.sh" \
	"${TARGET_DIR}/usr/bin/gadget-ctl"

# 5. Create mount point for optional local access to the FAT32 USB drive partition
install -d -m 0755 "${TARGET_DIR}/mnt/usbdisk"

echo "[post-build] Done."
