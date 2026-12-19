/* goodix_frame.c - 帧层（明文命令帧 / TLS 帧 / 响应帧的封装与解析）
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * == 明文命令帧 ==
 *   [0]    = 0xA0（类型；低半字节保留上一次的值，首次为 0）
 *   [1:2]  = 载荷长度 LE = datalen + 4
 *            （载荷 = cmd[1] + len[2] + data[datalen] + cks[1]）
 *   [3]    = 帧头校验和：(b0 + b1 + b2) & 0xFF
 *   [4]    = 命令字节：(cmd0<<4)|(cmd1<<1)  [仅不等待 ACK 时 |1]
 *   [5:6]  = datalen + 1 (LE)
 *   [7..]  = 数据
 *   [末]   = 数据校验和：0xAA - (sum(data) + (dlen+1) + ((dlen+1)>>8) + cmd)
 *   总长   = datalen + 8
 *
 * == TLS 帧（类型 0xB）==
 *   [0]    = 0xB0
 *   [1:2]  = TLS 记录长度 (LE)   <- 载荷 = 原始 TLS 记录
 *   [3]    = 帧头校验和
 *   [4..]  = TLS 记录（帧级无末尾校验和：载荷直接交给 TLS 层）
 *
 * == 响应帧 ==
 *   [0]    = 0xA0|0xB0|0xC0（类型，高半字节 0xA/0xB/0xC）
 *   [1:2]  = 载荷长度 LE；总长 = 载荷 + 4
 *   [3]    = 帧头校验和
 *   [4]    = 响应命令字节（type<<4|sub<<1|more）
 *   [5:6]  = 数据长度 LE
 *   [7..]  = 数据（+ 末尾校验和或 0x88）
 *
 * 传输：按 64 字节块发送，每块补齐到 64 字节。
 */
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include "goodix.h"

static inline uint8_t hdr_cks(uint8_t a, uint8_t b, uint8_t c)
{ return (uint8_t)(a + b + c); }

/* 数据校验和：0xAA - (sum(data) + (len+1) + ((len+1)>>8) + cmd)
 * 校验和用不含 more 位的命令字节，故 cks_cmd = cmd & 0xFE。 */
static inline uint8_t data_cks(uint8_t cmd, const uint8_t *data, uint16_t len)
{
    uint8_t s = (uint8_t)((cmd & 0xFE) + (len + 1) + ((len + 1) >> 8));
    for (uint16_t i = 0; i < len; i++)
        s += data[i];
    return (uint8_t)(0xAA - s);
}

/* 将缓冲区按 64B 零填充块发送 */
static int usb_send_chunks(struct goodix_dev *d, const uint8_t *frame, uint16_t total)
{
    uint16_t off = 0;
    while (off < total) {
        uint8_t chunk[64];
        uint16_t n = total - off;
        if (n > 64)
            n = 64;
        memset(chunk, 0, sizeof(chunk));
        memcpy(chunk, &frame[off], n);
        if (gx_usb_write(d, chunk, 64) != 64)
            return -2;
        off = (uint16_t)(off + n);
    }
    return 0;
}

/* 命令帧与 TLS 共用外层包头。先检查长度，再加上协议开销。 */
static int send_frame(struct goodix_dev *d, uint8_t type, uint8_t cmd,
                      const uint8_t *data, uint16_t len)
{
    const int plain = type == GF_TYPE_PLAIN;
    const size_t overhead = plain ? 8 : 4;
    if (len > MAX_FRAME - overhead || (len && !data))
        return -1;

    const uint16_t total = len + overhead;
    const uint16_t payload = total - 4;
    uint8_t *frame = malloc(total);
    if (!frame)
        return -1;

    frame[0] = type;
    frame[1] = (uint8_t)payload;
    frame[2] = (uint8_t)(payload >> 8);
    frame[3] = hdr_cks(type, frame[1], frame[2]);
    if (plain) {
        frame[4] = cmd;
        frame[5] = (uint8_t)(len + 1);
        frame[6] = (uint8_t)((len + 1) >> 8);
        frame[total - 1] = data_cks(cmd, data, len);
    }
    if (len)
        memcpy(frame + (plain ? 7 : 4), data, len);
    int result = usb_send_chunks(d, frame, total);
    free(frame);
    return result;
}

int gx_send_cmd_frame(struct goodix_dev *d, uint8_t cmd,
                      const uint8_t *data, uint16_t datalen)
{
    return send_frame(d, GF_TYPE_PLAIN, cmd, data, datalen);
}

int gx_send_tls_frame(struct goodix_dev *d, const uint8_t *record, uint16_t rlen)
{
    return send_frame(d, GF_TYPE_TLS, 0, record, rlen);
}

static int64_t monotonic_ms(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts))
        return -1;
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

/* 首包与续包共用截止时间。调用方提供 MAX_FRAME 字节缓冲。 */
int gx_read_frame(struct goodix_dev *d, uint8_t *frame, uint16_t *len, int tmo)
{
    uint8_t buf[64];
    size_t used = 0, total = 0;
    *len = 0;
    int64_t start = monotonic_ms();
    if (start < 0)
        return -1;
    const int64_t end = start + (tmo > 0 ? tmo : 2000);
    for (;;) {
        int64_t now = monotonic_ms();
        if (now < 0 || now >= end)
            return -1;
        int wait = end - now > 100 ? 100 : (int)(end - now);
        int n = gx_usb_read(d, buf, sizeof(buf), wait);
        if (n <= 0 || n > (int)sizeof(buf))
            continue;
        if (!used) {
            unsigned type = buf[0] >> 4;
            if (n < 4 || type < 0xA || type > 0xC ||
                buf[3] != hdr_cks(buf[0], buf[1], buf[2]))
                continue;
            total = 4u + (buf[1] | (buf[2] << 8));
            if (total <= 4 || total > MAX_FRAME)
                continue;
        }
        size_t count = (size_t)n < total - used ? (size_t)n : total - used;
        memcpy(frame + used, buf, count);
        used += count;
        if (used == total) {
            *len = (uint16_t)total;
            return 0;
        }
    }
}

/* 发送 NOP 命令：发送 (dev, 0, 0, {0,0,0,0}, 4, 0, 0)
 *   cmd0=0 cmd1=0, a7=0 -> more=1, a6=0 -> 无校验和 (0x88)。
 *   帧：A0 08 00 A8 01 05 00 00 00 00 00 88  （pcap 报文 17 验证）
 * 在读取 EVK 版本 / 设置驱动状态 / 读取 MCU 状态之前发送。
 */
int gx_send_nop(struct goodix_dev *d)
{
    static const uint8_t frame[] = {
        0xA0, 8, 0, 0xA8, 1, 5, 0, 0, 0, 0, 0, 0x88
    };
    return usb_send_chunks(d, frame, sizeof(frame));
}
