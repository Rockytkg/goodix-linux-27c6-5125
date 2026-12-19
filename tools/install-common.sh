# SPDX-License-Identifier: GPL-2.0-or-later
# Shared by the two Bash installers.
goodix_check_tls() {
  gcc -E -x c -include mbedtls/ssl.h /dev/null >/dev/null
}

goodix_prepare_sources() {
  local D
  D="$SRC/libfprint/drivers/goodixgf"
  mkdir -p "$D/core"
  cp "$GOODIX_LINUX/src/goodixgf.c" "$D/"
  cp "$GOODIX_LINUX/src/transport.c" \
     "$GOODIX_LINUX/src/goodix_frame.c" \
     "$GOODIX_LINUX/src/goodix_cmd.c" \
     "$GOODIX_LINUX/src/goodix_psk.c" \
     "$GOODIX_LINUX/src/goodix_tls.c" \
     "$GOODIX_LINUX/src/goodix_fwupdate.c" \
     "$GOODIX_LINUX/src/goodix_init.c" \
     "$GOODIX_LINUX/src/goodix_capture.c" \
     "$GOODIX_LINUX/src/goodix_base.c" \
     "$GOODIX_LINUX/src/goodix_otp.c" \
     "$GOODIX_LINUX/src/goodix_imgproc.c" \
     "$GOODIX_LINUX/src/goodix_crc.c" \
     "$D/core/"
  cp "$GOODIX_LINUX/include/goodix_capture_frame.h" "$GOODIX_LINUX/include/goodix.h" \
     "$GOODIX_LINUX/include/goodix_imgproc.h" "$D/core/"
  # goodix_fw.h（厂商固件镜像）可选：没有时驱动只比较版本，绝不擦除或烧写。
  # 同时删除上次运行留在源码树里的旧副本，避免被沿用。
  if [ -f "$GOODIX_LINUX/include/goodix_fw.h" ]; then
    cp "$GOODIX_LINUX/include/goodix_fw.h" "$D/core/"
  else
    rm -f "$D/core/goodix_fw.h"
  fi


  # Only touch source files with CRLF. Skip Git metadata and generated files.
  find "$SRC" -type d \( -name .git -o -name build -o -name 'build-*' -o -name .venv \) -prune -o \
    -type f \( -name '*.[ch]' -o -name '*.cpp' -o -name '*.hpp' -o -name '*.build' \
      -o -name meson_options.txt -o -name '*.py' -o -name '*.xml' \) \
    -exec bash -ec '
      for file do
        if LC_ALL=C grep -Iq "$(printf "\\r")$" "$file"; then
          sed -i "s/\\r$//" "$file"
        fi
      done
    ' bash {} +
}

goodix_build_install() {
  local options=()
  if [[ -f build/meson-private/coredata.dat ]]; then
    options+=(--reconfigure)
  fi
  meson setup build "${options[@]}" --prefix=/usr --libdir="$LIBDIR" \
    -Ddrivers=goodixgf -Ddoc=false -Dudev_rules=enabled -Dudev_hwdb=enabled \
    -Dintrospection=true
  ninja -C build
  sudo meson install -C build --no-rebuild
  sudo ldconfig
}
