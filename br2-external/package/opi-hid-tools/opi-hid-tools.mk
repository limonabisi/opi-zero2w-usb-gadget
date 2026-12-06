################################################################################
#
# opi-hid-tools
#
################################################################################

OPI_HID_TOOLS_SITE = $(BR2_EXTERNAL_OPI_GADGET_PATH)/package/opi-hid-tools/src
OPI_HID_TOOLS_SITE_METHOD = local
OPI_HID_TOOLS_LICENSE = MIT

define OPI_HID_TOOLS_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) \
		CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS)" \
		LDFLAGS="$(TARGET_LDFLAGS)" \
		-C $(@D) all
endef

define OPI_HID_TOOLS_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/hid-kbd $(TARGET_DIR)/usr/bin/hid-kbd
	$(INSTALL) -D -m 0755 $(@D)/hid-mouse $(TARGET_DIR)/usr/bin/hid-mouse
	$(INSTALL) -D -m 0755 $(@D)/hid-ducky $(TARGET_DIR)/usr/bin/hid-ducky
endef

$(eval $(generic-package))
