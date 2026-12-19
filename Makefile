# SPDX-License-Identifier: GPL-2.0-or-later
CC      ?= gcc
CFLAGS  ?= -O2 -Wall -Wextra -Iinclude $(shell pkg-config --cflags libusb-1.0)
# openssl: pkg-config available on Debian/Ubuntu
OPENSSL_CFLAGS := $(shell pkg-config --cflags openssl 2>/dev/null)
OPENSSL_LIBS   := $(shell pkg-config --libs openssl 2>/dev/null)
ifneq ($(strip $(OPENSSL_LIBS)),)
  CFLAGS += $(OPENSSL_CFLAGS)
  LIBS   += $(OPENSSL_LIBS)
else
  LIBS   += -lcrypto
endif
# mbedtls: often no .pc file -> link directly
LIBS += -lmbedtls -lmbedx509 -lmbedcrypto
LIBS += $(shell pkg-config --libs libusb-1.0)
LIBS += -lz
# goodix_imgproc.c 的 SIGFM 反锐化增强用 expf/ceilf/lroundf
LIBS += -lm

SRCS := src/transport.c src/goodix_frame.c src/goodix_cmd.c \
        src/goodix_psk.c src/goodix_tls.c src/goodix_fwupdate.c \
        src/goodix_init.c src/goodix_capture.c src/goodix_base.c \
        src/goodix_otp.c src/goodix_imgproc.c src/goodix_crc.c src/main.c
OBJS := $(SRCS:.c=.o)

all: goodix-cli

goodix-cli: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LIBS)

# 通用规则只依赖公共头。goodix_fw.h 是 803KB 的固件数据表，只有
# goodix_fwupdate.c 用到——放进通用依赖会让它一改动就全量重编。
%.o: %.c include/goodix.h include/goodix_imgproc.h
	$(CC) $(CFLAGS) -c -o $@ $<

src/goodix_fwupdate.o: src/goodix_fwupdate.c $(wildcard include/goodix_fw.h)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) goodix-cli image-*.pgm

.PHONY: all clean

.PHONY: check
check:
	@set -eu; test_bin=$$(mktemp ./test-goodix.XXXXXX); \
	trap 'rm -f "$$test_bin"' EXIT; \
	$(CC) $(CFLAGS) -UNDEBUG tools/test_imgproc.c src/goodix_imgproc.c -lm -o "$$test_bin"; \
	env -u GOODIX_DUMP_IMGPROC "$$test_bin"; \
	$(CC) $(CFLAGS) -UNDEBUG tools/test_capture.c src/goodix_crc.c -lm -o "$$test_bin"; \
	"$$test_bin"; \
	$(CC) $(CFLAGS) -UNDEBUG tools/test_frame.c src/goodix_frame.c -o "$$test_bin"; \
	"$$test_bin"
	@for script in install-goodixgf*.sh tools/install-common.sh; do bash -n "$$script" || exit 1; done

src/goodix_capture.o: include/goodix_capture_frame.h
