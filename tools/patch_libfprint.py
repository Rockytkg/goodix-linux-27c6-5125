# SPDX-License-Identifier: GPL-2.0-or-later
import sys

src = sys.argv[1]

# --- 3a. 根 meson.build：为 goodixgf 追加 optional_deps ---
# fork 构建系统用 default_drivers + driver_helper_mapping + optional_deps，
# 无 drivers_info dict；goodixgf 的 mbedtls/openssl
# 依赖在此注入（白盒 AES/HMAC 用 OpenSSL libcrypto）。
p = src + '/meson.build'
s = open(p).read()
if "'goodixgf'" not in s:
    anchor = "if udev_rules.disabled()\n"
    block = """# goodixgf: TLS-PSK 通道（mbedtls）+ 白盒 AES/HMAC（OpenSSL libcrypto）。
if 'goodixgf' in drivers
  optional_deps += [
    cc.find_library('mbedtls'),
    cc.find_library('mbedx509'),
    cc.find_library('mbedcrypto'),
    cc.find_library('crypto'),
  ]
endif

"""
    if anchor not in s:
        sys.exit("!! 根 meson.build 中找不到 'if udev_rules.disabled()' 锚点（fork 版本变化？），"
                 "请手动在 optional_deps 收集后加 goodixgf 依赖块")
    s = s.replace(anchor, block + anchor, 1)
    open(p, 'w').write(s)

# --- 3b. libfprint/meson.build：driver_sources 注册（fork 用数组格式） ---
# 已存在 goodixgf 条目时（本脚本之前跑过）整体替换，保证新增/删除核心源
# 文件（如 goodix_crc.c）能幂等生效；不存在时在 goodixmoc 之后追加。
p = src + '/libfprint/meson.build'
s = open(p).read()
entry = """    'goodixgf' :
        [ 'drivers/goodixgf/goodixgf.c',
          'drivers/goodixgf/core/transport.c',
          'drivers/goodixgf/core/goodix_frame.c',
          'drivers/goodixgf/core/goodix_cmd.c',
          'drivers/goodixgf/core/goodix_psk.c',
          'drivers/goodixgf/core/goodix_tls.c',
          'drivers/goodixgf/core/goodix_fwupdate.c',
          'drivers/goodixgf/core/goodix_init.c',
          'drivers/goodixgf/core/goodix_capture.c',
          'drivers/goodixgf/core/goodix_base.c',
          'drivers/goodixgf/core/goodix_otp.c',
          'drivers/goodixgf/core/goodix_imgproc.c',
          'drivers/goodixgf/core/goodix_crc.c' ],
"""
if "'goodixgf'" in s:
    import re
    pat = re.compile(r"    'goodixgf' :\n        \[.*?\],\n", re.S)
    if not pat.search(s):
        sys.exit("!! libfprint/meson.build 中 goodixgf 条目格式异常，请手动检查")
    s = pat.sub(entry, s, count=1)
else:
    anchor = "    'goodixmoc' :\n        [ 'drivers/goodixmoc/goodix.c', 'drivers/goodixmoc/goodix_proto.c' ],\n"
    if anchor not in s:
        sys.exit("!! libfprint/meson.build 中找不到 goodixmoc 源文件锚点（fork 结构变化？），"
                 "请手动在 driver_sources 中加 goodixgf 条目")
    s = s.replace(anchor, anchor + entry, 1)
open(p, 'w').write(s)

# --- 3c. sigfm/meson.build：OpenCV pkg-config 名 opencv4/opencv5 双兼容 ---
# pkg-config 名随 OpenCV 版本而异：4.x 为 opencv4，5.x 为 opencv5
# （features2d 模块同时更名为 features，兼容头 features2d.hpp 仍在），
# 与发行版无关（Debian/Fedora 当前 4.x，CachyOS/Arch 滚动 5.x）。
# 两者均满足 SIFT >= 4.5，逐一探测。fork 可能因 meson submodule 重置
# 回到 dependency('opencv4')，此步幂等保证每次运行都适配。
p = src + '/libfprint/sigfm/meson.build'
s = open(p).read()
if "'opencv5'" not in s:
    old = "opencv = dependency('opencv4', required: true)"
    new = """# OpenCV 的 pkg-config 名随版本而异：4.x 为 opencv4，5.x 为 opencv5
# （features2d 模块更名为 features，兼容头仍在）。
opencv = dependency('opencv4', required: false)
if not opencv.found()
  opencv = dependency('opencv5', required: true)
endif"""
    if old not in s:
        sys.exit("!! sigfm/meson.build 中找不到 opencv4 依赖行（fork 结构变化？），"
                 "请手动在 sigfm/meson.build 中加 opencv5 回退")
    s = s.replace(old, new, 1)
    open(p, 'w').write(s)

# --- 3d. sigfm/sigfm.cpp：两处匹配修复（防止冒认） ---
# 已向上游 libfprint !530 提交；fork 合入之前在此应用。
# 1. match::operator< 只比较 p1.y，std::set 每一行关键点只保留一个对应，
#    其余被静默丢弃。
# 2. 位移 <= 2px 的对应来自传感器固定图案（每帧同一像素，与手指无关），
#    而不是手指：不过滤时冒认帧得分 2000-13000，阈值仅 20。
p = src + '/libfprint/sigfm/sigfm.cpp'
s = orig = open(p).read()
old = """        return (this->p1.y < right.p1.y) ||
               ((this->p1.y < right.p1.y) && this->p1.x < right.p1.x);
"""
new = """        return std::tie(p1.y, p1.x, p2.y, p2.x) <
               std::tie(right.p1.y, right.p1.x, right.p2.y, right.p2.x);
"""
s = s.replace(old, new, 1)
if 'min_displacement' not in s:
    fixes = [
        ("constexpr auto min_match = 5;\n",
         """constexpr auto min_match = 5;
// Correspondences whose keypoints sit at (almost) the same sensor pixel come
// from the sensor's fixed pattern, not from the finger: they are dropped.
constexpr auto min_displacement = 2.0;
"""),
        ("""                matches_unique.emplace(
                    match{frame->keypoints.at(match_1.queryIdx).pt,
                          enrolled->keypoints.at(match_1.trainIdx).pt});
""",
         """                const cv::Point2f& kp1 = frame->keypoints.at(match_1.queryIdx).pt;
                const cv::Point2f& kp2 = enrolled->keypoints.at(match_1.trainIdx).pt;
                if (cv::norm(kp1 - kp2) <= min_displacement)
                    continue;
                matches_unique.emplace(match{kp1, kp2});
"""),
    ]
    for old, new in fixes:
        if old not in s:
            sys.exit("!! sigfm/sigfm.cpp 中找不到 SIGFM 匹配锚点（fork 结构变化？），"
                     "请按 3d 步骤上方说明手动应用这两处修复")
        s = s.replace(old, new, 1)
if s != orig:
    open(p, 'w').write(s)
print('patched: optional_deps + driver_sources (goodixgf) + sigfm opencv fallback + sigfm matching fixes')
