#!/bin/sh
set -eu

BOARD_DIR="$(dirname "$0")"
STORAGE_SIZE_MB="${STORAGE_SIZE_MB:-512}"
DISK_LABEL="${DISK_LABEL:-OPI_DRIVE}"

# Validate STORAGE_SIZE_MB (FAT32 requires >= 64 MB)
case "${STORAGE_SIZE_MB}" in
	''|*[!0-9]*)
		echo "[post-image] ERROR: STORAGE_SIZE_MB must be an integer (got '${STORAGE_SIZE_MB}')" >&2
		exit 1
		;;
esac
if [ "${STORAGE_SIZE_MB}" -lt 64 ]; then
	echo "[post-image] ERROR: STORAGE_SIZE_MB must be at least 64 MB for FAT32 (got ${STORAGE_SIZE_MB})" >&2
	exit 1
fi

echo "[post-image] Generating SD card image (FAT32 USB drive = ${STORAGE_SIZE_MB} MB, label = ${DISK_LABEL})..."

# Stage initial files for the FAT32 USB storage partition
rm -rf "${BINARIES_DIR}/usbdisk"
install -d -m 0755 "${BINARIES_DIR}/usbdisk"
install -m 0644 "${BOARD_DIR}/usbdisk-template/README.txt" "${BINARIES_DIR}/usbdisk/README.txt"
install -m 0644 "${BOARD_DIR}/usbdisk-template/payload.txt" "${BINARIES_DIR}/usbdisk/payload.txt"

# Render genimage.cfg from template
GENIMAGE_CFG="${BINARIES_DIR}/genimage.cfg"
sed \
	-e "s/@STORAGE_SIZE_MB@/${STORAGE_SIZE_MB}/g" \
	-e "s/@DISK_LABEL@/${DISK_LABEL}/g" \
	"${BOARD_DIR}/genimage.cfg.in" > "${GENIMAGE_CFG}"

GENIMAGE_TMP="${BUILD_DIR}/genimage.tmp"
rm -rf "${GENIMAGE_TMP}"

# Ensure genimage uses Buildroot's host-dosfstools (mkdosfs) and host-mtools (mcopy)
export PATH="${HOST_DIR}/bin:${HOST_DIR}/sbin:${PATH}"

# Run Buildroot's host genimage
"${HOST_DIR}/bin/genimage" \
	--rootpath "${TARGET_DIR}" \
	--tmppath "${GENIMAGE_TMP}" \
	--inputpath "${BINARIES_DIR}" \
	--outputpath "${BINARIES_DIR}" \
	--config "${GENIMAGE_CFG}"

rm -rf "${GENIMAGE_TMP}"
echo "[post-image] Successfully built ${BINARIES_DIR}/sdcard.img"
