# SPDX-License-Identifier: GPL-2.0-or-later
.SUFFIXES:
.DELETE_ON_ERROR:
PREFIX ?= /usr/local
LIBDIR := $(PREFIX)/lib/goodix-5125
LIB := libfprint-2.so.2
RULE := /etc/udev/rules.d/70-goodix-5125.rules
UNIT := /etc/systemd/system/fprintd.service.d/90-goodix-5125.conf
CFLAGS ?= -O2 -Wall -Wextra
PKG_CONFIG ?= pkg-config
USB_FLAGS = $(shell $(PKG_CONFIG) --cflags libusb-1.0)
.PHONY: all driver check install uninstall reload clean
all: driver

driver:
	@test -f build/driver/build.ninja || meson setup build/driver
	meson compile -C build/driver

install: driver
	install -Dm755 build/driver/$(LIB) "$(DESTDIR)$(LIBDIR)/$(LIB)"
	install -Dm644 70-goodix.rules "$(DESTDIR)$(RULE)"
	install -d "$(DESTDIR)$(dir $(UNIT))"
	printf '%s\n' '[Service]' 'Environment="LD_LIBRARY_PATH=$(LIBDIR)"' > "$(DESTDIR)$(UNIT)"
	$(MAKE) reload

uninstall:
	$(RM) "$(DESTDIR)$(UNIT)" "$(DESTDIR)$(RULE)" "$(DESTDIR)$(LIBDIR)/$(LIB)"
	$(MAKE) reload

reload:
ifeq ($(strip $(DESTDIR)),)
	systemctl daemon-reload
	udevadm control --reload-rules
	udevadm trigger --subsystem-match=usb --attr-match=idVendor=27c6 --attr-match=idProduct=5125
	systemctl restart fprintd.service
endif

.PHONY: clean-driver clean-tests clean-legacy rebuild
clean-driver:
	$(RM) -r build/driver

clean-tests:
	$(RM) -r build/tests

# Older builds placed object files beside the CLI sources.
clean-legacy:
	$(RM) goodix-cli $(wildcard src/*.o src/*.d)
	$(RM) -r build/cli

clean: clean-driver clean-tests clean-legacy
	@if test -d build; then rmdir --ignore-fail-on-non-empty build; fi

rebuild: clean
	$(MAKE) all

include tests/check.mk

.PHONY: deps
deps:
	@. /etc/os-release; case " $$ID $$ID_LIKE " in \
	  *" arch "*) echo "sudo pacman -S --needed base-devel meson ninja glib2 glib2-devel libgusb libusb opencv mbedtls openssl zlib fprintd usbutils" ;; \
	  *" debian "*) echo "sudo apt install build-essential meson ninja-build pkg-config libglib2.0-dev libgusb-dev libusb-1.0-0-dev libopencv-dev libmbedtls-dev libssl-dev zlib1g-dev fprintd usbutils" ;; \
	  *" fedora "*|*" rhel "*|*" centos "*) echo "sudo dnf install make gcc gcc-c++ meson ninja-build pkgconf-pkg-config glib2-devel libgusb-devel libusb1-devel opencv-devel mbedtls-devel openssl-devel zlib-devel fprintd usbutils" ;; \
	  *) echo "See README.md for dependencies" >&2; exit 1 ;; \
	esac
