# Goodix 27c6:5125 Linux 指纹驱动

简体中文 · [English](README.en.md) · [固件说明](firmware/README.md)

本项目让 fprintd 通过 USB 采集指纹，并在本机使用 SIGFM 提取和匹配特征。适用于使用 systemd 和 udev 的 Linux 系统。安装后，fprintd 使用专用的 libfprint，**仅支持 27c6:5125**。同一台电脑上的其他指纹设备可能无法继续通过 fprintd 使用。

> **保留密码登录方式。** 初始化设备时，驱动可能写入固件和配对数据，影响双系统中的指纹功能。请保持供电。卸载驱动无法回退固件。

## 确认设备和依赖

安装 GNU Make 和 usbutils，在仓库根目录运行以下命令。

```sh
lsusb -d 27c6:5125
make deps
```

如果 lsusb 没有输出，请先检查 USB ID 和 BIOS 中的指纹设备设置。`make deps` 读取 `/etc/os-release` 并打印安装命令。核对包名后手动执行该命令。

- **Arch Linux** — 先运行 `sudo pacman -Syu`，确认已安装提供 glib-mkenums 的 glib2-devel。
- **Debian / Ubuntu** — 先运行 `sudo apt update`。Ubuntu 可能需要启用 universe。
- **Fedora** — 部分版本由 zlib-ng-compat-devel 提供 zlib-devel。
- **RHEL / Rocky / AlmaLinux** — 可能需要启用 CodeReady Builder 或 CRB 和 EPEL。用 `dnf info mbedtls-devel opencv-devel libgusb-devel` 核对软件包。

以上是依赖安装指引，各版本尚未逐一实机验证。手动构建需要 C11 和 C++17 编译器、Meson ≥ 0.60、Ninja、pkg-config、fprintd，以及 GLib、GUsb、libusb、OpenCV ≥ 4.5、mbed TLS、OpenSSL 和 zlib 的开发包。

## 构建和安装

以普通用户编译并运行离线测试。两步都成功后再安装。

```sh
make
make check
sudo make install
```

安装会重新加载 udev 规则并重启 fprintd。系统库保留在原处。默认安装路径如下。

- `/usr/local/lib/goodix-5125/libfprint-2.so.2`
- `/etc/systemd/system/fprintd.service.d/90-goodix-5125.conf`
- `/etc/udev/rules.d/70-goodix-5125.rules`

## 录入和验证

使用需要录入指纹的账户运行以下命令。每次按压后完全抬起手指，下次稍微调整位置。

```sh
fprintd-enroll
fprintd-verify
```

确认验证成功后，再按照发行版文档配置登录认证。安装程序不会修改 PAM。此版本使用 SIGFM 模板，无法导入 NBIS 模板。

## 排查问题

- **找不到设备** — 关闭可能占用设备的诊断工具，用 `systemctl cat fprintd.service` 确认已加载 90-goodix-5125.conf。
- **录入反复重试** — 清洁传感器，按压时保持手指平稳。用 `journalctl -b -u fprintd.service --no-pager` 查看本次启动的日志。

[提交问题](https://github.com/Rockytkg/goodix-linux-27c6-5125/issues)时请提供发行版及版本、USB ID、已知的固件版本、复现步骤和脱敏的错误信息。请勿上传用户名、指纹图像、模板、配对密钥或原始抓包。

## 卸载

```sh
sudo make uninstall
```

卸载会移除上述三个文件并重启 fprintd，保留已有指纹数据。系统驱动可能无法读取 SIGFM 模板。

## 开发和打包

- `make clean-driver` 和 `make clean-tests` 分别清理驱动和测试产物。
- `make clean` 清理所有构建产物和旧版 CLI 残留。`make rebuild` 清理后重新构建默认驱动。
- `make install DESTDIR="$PWD/pkg"` 将文件暂存到 `pkg/`，跳过服务操作。

## 来源与许可

项目原创代码主要采用 [GPL-2.0-or-later](LICENSE)。驱动适配层采用 LGPL-2.1-or-later。内置的 [libfprint 和 SIGFM](https://github.com/goodix-fp-linux-dev/libfprint/tree/7ebe0c809b4d1df3400e84299a4ec4acdea84590) 已针对本设备裁剪，详见 [COPYING](licenses/libfprint/COPYING) 和各源码文件声明。设备实现参考了 [sorguido/goodix-27c6-5125](https://github.com/sorguido/goodix-27c6-5125)。[厂商固件及其内嵌副本](firmware/README.md) 不在上述开源许可范围内。
