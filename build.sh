#!/usr/bin/env bash
# ==============================================================================
# build.sh - Build ultra-fast Orange Pi Zero 2W 1GB USB Composite Gadget Image
#
# Usage:
#   ./build.sh
#   STORAGE_SIZE_MB=1024 DISK_LABEL=MYUSB KEYMAP=tr ./build.sh
#
# Output:
#   output/opi-zero2w-fastgadget-<STORAGE_SIZE_MB>mb.img.gz
#   output/opi-zero2w-fastgadget-<STORAGE_SIZE_MB>mb.img.gz.sha256
# ==============================================================================

set -euo pipefail

umask 0022

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EXT_DIR="${SCRIPT_DIR}/br2-external"
BR_DIR="${SCRIPT_DIR}/buildroot"
BUILD_DIR="${SCRIPT_DIR}/build"
DL_DIR="${SCRIPT_DIR}/dl"
OUT_DIR="${SCRIPT_DIR}/output"

BUILDROOT_BRANCH="${BUILDROOT_BRANCH:-2025.02.x}"
STORAGE_SIZE_MB="${STORAGE_SIZE_MB:-512}"
DISK_LABEL="${DISK_LABEL:-OPI_DRIVE}"
KEYMAP="${KEYMAP:-tr}"
AUTORUN_FROM_DISK="${AUTORUN_FROM_DISK:-1}"
JOBS="${JOBS:-$(nproc)}"

# Buildroot refuses PATH entries containing spaces (common under WSL2)
export PATH="/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin"
export STORAGE_SIZE_MB
export DISK_LABEL

echo "=================================================================="
echo " Orange Pi Zero 2W 1GB - Ultra-Fast USB Composite Gadget Builder"
echo "=================================================================="
echo " Buildroot branch  : ${BUILDROOT_BRANCH}"
echo " FAT32 USB storage : ${STORAGE_SIZE_MB} MB (label: ${DISK_LABEL})"
echo " Default keymap    : ${KEYMAP}"
echo " Disk autorun      : ${AUTORUN_FROM_DISK}"
echo " Parallel jobs     : ${JOBS}"
echo "=================================================================="

# Validate FAT32 volume label (max 11 chars, uppercase alnum/underscore)
DISK_LABEL="$(printf '%s' "${DISK_LABEL}" | tr '[:lower:]' '[:upper:]' | tr -cd 'A-Z0-9_' | cut -c1-11)"
[ -n "${DISK_LABEL}" ] || DISK_LABEL="OPI_DRIVE"
export DISK_LABEL

# 1. Fetch Buildroot LTS if not already present
if [ ! -d "${BR_DIR}/.git" ] && [ ! -f "${BR_DIR}/Makefile" ]; then
	echo "[build] Cloning Buildroot (${BUILDROOT_BRANCH})..."
	if ! git clone --depth 1 --branch "${BUILDROOT_BRANCH}" \
		https://gitlab.com/buildroot.org/buildroot.git "${BR_DIR}"; then
		echo "[build] GitLab clone failed, falling back to GitHub mirror..."
		git clone --depth 1 --branch "${BUILDROOT_BRANCH}" \
			https://github.com/buildroot/buildroot.git "${BR_DIR}"
	fi
fi

# 2. Ensure all scripts inside br2-external are executable (handles Windows git checkouts)
chmod +x \
	"${EXT_DIR}/board/orangepi-zero2w-gadget/post-build.sh" \
	"${EXT_DIR}/board/orangepi-zero2w-gadget/post-image.sh" \
	"${EXT_DIR}/board/orangepi-zero2w-gadget/rootfs-overlay/etc/init.d/rcS" \
	"${EXT_DIR}/board/orangepi-zero2w-gadget/rootfs-overlay/etc/init.d/S01usb-gadget" \
	"${EXT_DIR}/board/orangepi-zero2w-gadget/rootfs-overlay/etc/gadget/autorun.sh" \
	"${EXT_DIR}/board/orangepi-zero2w-gadget/rootfs-overlay/usr/bin/gadget-ctl"

# 3. Apply runtime config overrides (KEYMAP / AUTORUN_FROM_DISK) into gadget.conf
GADGET_CONF="${EXT_DIR}/board/orangepi-zero2w-gadget/rootfs-overlay/etc/gadget/gadget.conf"
sed -i \
	-e "s/^KEYMAP=.*/KEYMAP=\"${KEYMAP}\"/" \
	-e "s/^AUTORUN_FROM_DISK=.*/AUTORUN_FROM_DISK=\"${AUTORUN_FROM_DISK}\"/" \
	"${GADGET_CONF}"

# 4. Configure Buildroot: start from verified upstream orangepi_zero2w_defconfig,
#    then merge our fast-boot + composite USB gadget fragment on top.
mkdir -p "${BUILD_DIR}" "${DL_DIR}" "${OUT_DIR}"

echo "[build] Loading upstream orangepi_zero2w_defconfig..."
make -C "${BR_DIR}" \
	BR2_EXTERNAL="${EXT_DIR}" \
	BR2_DL_DIR="${DL_DIR}" \
	O="${BUILD_DIR}" \
	orangepi_zero2w_defconfig

echo "[build] Merging fastgadget.fragment..."
"${BR_DIR}/support/kconfig/merge_config.sh" -m -O "${BUILD_DIR}" \
	"${BUILD_DIR}/.config" \
	"${EXT_DIR}/configs/fastgadget.fragment"

make -C "${BR_DIR}" \
	BR2_EXTERNAL="${EXT_DIR}" \
	BR2_DL_DIR="${DL_DIR}" \
	O="${BUILD_DIR}" \
	olddefconfig

# Sanity-check critical symbols survived olddefconfig
echo "[build] Verifying merged Buildroot configuration..."
grep -E '^(BR2_TOOLCHAIN_EXTERNAL_BOOTLIN_AARCH64_GLIBC_STABLE|BR2_PACKAGE_OPI_HID_TOOLS|BR2_PACKAGE_HOST_DTC|BR2_PACKAGE_HOST_DOSFSTOOLS|BR2_PACKAGE_HOST_MTOOLS|BR2_TARGET_UBOOT_BOARD_DEFCONFIG)=' "${BUILD_DIR}/.config"

# 5. Compile ATF + U-Boot + stripped Linux kernel + BusyBox + opi-hid-tools + sdcard.img
# Note: Buildroot requires BR2_JLEVEL for safe parallel compilation (never top-level make -j)
echo "[build] Starting Buildroot build (BR2_JLEVEL=${JOBS})..."
make -C "${BR_DIR}" \
	BR2_EXTERNAL="${EXT_DIR}" \
	BR2_DL_DIR="${DL_DIR}" \
	BR2_JLEVEL="${JOBS}" \
	O="${BUILD_DIR}"

# 6. Compress final SD card image (empty FAT32 space compresses to a few MB)
IMG_SRC="${BUILD_DIR}/images/sdcard.img"
OUT_NAME="opi-zero2w-fastgadget-${STORAGE_SIZE_MB}mb.img.gz"
OUT_PATH="${OUT_DIR}/${OUT_NAME}"

if [ ! -f "${IMG_SRC}" ]; then
	echo "[build] ERROR: Expected image not found at ${IMG_SRC}" >&2
	exit 1
fi

echo "[build] Compressing ${IMG_SRC} -> ${OUT_PATH}..."
gzip -9 -c "${IMG_SRC}" > "${OUT_PATH}"
(
	cd "${OUT_DIR}"
	sha256sum "${OUT_NAME}" > "${OUT_NAME}.sha256"
)

echo "=================================================================="
echo " BUILD COMPLETE!"
echo " Image    : ${OUT_PATH}"
echo " Size     : $(du -h "${OUT_PATH}" | cut -f1) (compressed) / $(du -h "${IMG_SRC}" | cut -f1) (raw)"
echo " Checksum : $(cat "${OUT_PATH}.sha256")"
echo "=================================================================="
