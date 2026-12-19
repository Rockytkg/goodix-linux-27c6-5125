# SPDX-License-Identifier: GPL-2.0-or-later
TESTS := $(addprefix build/tests/,imgproc capture frame geometry)

check: $(TESTS)
	@set -e; for test in $^; do env -u GOODIX_DUMP_IMGPROC "$$test"; done

build/tests/imgproc: tests/test_imgproc.c src/goodix_imgproc.c
build/tests/capture: tests/test_capture.c src/goodix_payload.c
build/tests/frame: tests/test_frame.c src/goodix_frame.c

$(filter-out build/tests/geometry,$(TESTS)): include/core/fpi-log.h $(wildcard include/*.h)
	@mkdir -p $(@D)
	$(CC) -Iinclude $(USB_FLAGS) $(shell $(PKG_CONFIG) --cflags glib-2.0) $(CPPFLAGS) $(CFLAGS) -UNDEBUG $(filter %.c,$^) $(LDFLAGS) $(shell $(PKG_CONFIG) --libs glib-2.0) -lm -o $@

build/tests/geometry: tests/test_geometry.cpp $(wildcard include/sigfm/*.hpp)
	@mkdir -p $(@D)
	$(CXX) -Iinclude $(CPPFLAGS) -O2 $(CXXFLAGS) -std=c++17 -UNDEBUG $< $(LDFLAGS) -o $@
