project('goodix-5125', [ 'c', 'cpp' ],
    version: '1.94.5',
    license: ['GPL-2.0-or-later', 'LGPL-2.1-or-later'],
    default_options: [
        'buildtype=release',
        'warning_level=1',
        'c_std=gnu11', 'cpp_std=c++17',
    ],
    meson_version: '>= 0.60')

gnome = import('gnome')

libfprint_conf = configuration_data()
libfprint_conf.set_quoted('LIBFPRINT_VERSION', meson.project_version())

cc = meson.get_compiler('c')
glib_min_version = '2.56'

glib_version_def = 'GLIB_VERSION_@0@_@1@'.format(
    glib_min_version.split('.')[0], glib_min_version.split('.')[1])
common_cflags = cc.get_supported_arguments([
    '-Wall',
    '-Wcast-align',
    '-Wformat-nonliteral',
    '-Wformat-security',
    '-Wformat=2',
    '-Wignored-qualifiers',
    '-Wlogical-op',
    '-Wmissing-declarations',
    '-Wmissing-format-attribute',
    '-Wmissing-include-dirs',
    '-Wmissing-noreturn',
    '-Wpointer-arith',
    '-Wshadow',
    '-Wswitch-enum',
    '-Wtype-limits',
    '-Wundef',
    '-Wunused',
    '-Werror=address',
    '-Werror=array-bounds',
    '-Werror=empty-body',
    '-Werror=init-self',
    '-Werror=int-to-pointer-cast',
    '-Werror=main',
    '-Werror=missing-braces',
    '-Werror=nonnull',
    '-Werror=redundant-decls',
    '-Werror=return-type',
    '-Werror=sequence-point',
    '-Werror=trigraphs',
    '-Werror=write-strings',
    '-fno-strict-aliasing',
    '-DGLIB_VERSION_MIN_REQUIRED=' + glib_version_def,
    '-DGLIB_VERSION_MAX_ALLOWED=' + glib_version_def,
    '-D_GNU_SOURCE',
    '-DG_LOG_DOMAIN="@0@"'.format(meson.project_name()),
])
c_cflags = cc.get_supported_arguments([
    '-Wimplicit-function-declaration',
    '-Wmissing-prototypes',
    '-Wnested-externs',
    '-Wold-style-definition',
    '-Wstrict-prototypes',
    '-Werror=implicit',
    '-Werror=pointer-to-int-cast',
])
add_project_arguments(common_cflags + c_cflags, language: 'c')
add_project_arguments(common_cflags, language: 'cpp')

soversion = 2

# Dependencies
glib_dep = dependency('glib-2.0', version: '>=' + glib_min_version)
gio_dep = dependency('gio-unix-2.0', version: '>=' + glib_min_version)
gobject_dep = dependency('gobject-2.0', version: '>=' + glib_min_version)
gusb_dep = dependency('gusb', version: '>= 0.2.0')
mathlib_dep = cc.find_library('m', required: false)

configure_file(output: 'config.h', configuration: libfprint_conf)
inc = include_directories('include', 'include/core', 'include/sigfm')
sources = files(
    'src/core/fp-context.c',
    'src/core/fp-device.c',
    'src/core/fp-image-device.c',
    'src/core/fp-image.c',
    'src/core/fp-print.c',
    'src/core/fpi-device.c',
    'src/core/fpi-image-device.c',
    'src/core/fpi-image.c',
    'src/core/fpi-print.c',
    'src/goodix_base.c',
    'src/goodix_capture.c',
    'src/goodix_cmd.c',
    'src/goodix_payload.c',
    'src/goodix_frame.c',
    'src/goodix_fwupdate.c',
    'src/goodix_imgproc.c',
    'src/goodix_init.c',
    'src/goodix_otp.c',
    'src/goodix_psk.c',
    'src/goodix_tls.c',
    'src/goodixgf.c',
    'src/sigfm/sigfm.cpp',
    'src/transport.c',
)
public_headers = files(
    'include/core/fp-context.h',
    'include/core/fp-device.h',
    'include/core/fp-image-device.h',
    'include/core/fp-image.h',
    'include/core/fp-print.h',
)
private_headers = files(
    'include/core/fpi-compat.h',
    'include/core/fpi-context.h',
    'include/core/fpi-device.h',
    'include/core/fpi-image-device.h',
    'include/core/fpi-image.h',
    'include/core/fpi-log.h',
    'include/core/fpi-minutiae.h',
    'include/core/fpi-print.h',
)
fp_enums = gnome.mkenums_simple('fp-enums',
    sources: public_headers,
    install_header: false,
)

fpi_enums = gnome.mkenums_simple('fpi-enums',
    sources: private_headers,
    install_header: false,
)

crypto_backend = cc.find_library('tfpsacrypto', required: false)
if not crypto_backend.found()
    crypto_backend = cc.find_library('mbedcrypto')
endif

# OpenCV 的 pkg-config 名随版本而异：4.x 为 opencv4，5.x 为 opencv5
# （features2d 模块更名为 features，兼容头仍在）。
opencv = dependency('opencv4', version: '>=4.5', required: false)
if not opencv.found()
  opencv = dependency('opencv5', required: true)
endif

deps = [
    gio_dep, glib_dep, gobject_dep, gusb_dep, mathlib_dep,
    dependency('libusb-1.0'), dependency('zlib'), dependency('libcrypto'),
    cc.find_library('mbedtls'), cc.find_library('mbedx509'),
    crypto_backend, opencv,
]

shared_library('fprint-2', sources, fp_enums, fpi_enums,
    include_directories: inc,
    soversion: soversion,
    link_args: '-Wl,--version-script,' + (meson.current_source_dir() / 'src/libfprint.ver'),
    link_depends: files('src/libfprint.ver'),
    dependencies: deps)
