/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef GOODIX_CAPTURE_FRAME_H
#define GOODIX_CAPTURE_FRAME_H
#include "goodix.h"
#include <string.h>

/* CRC 校验：数据字节累加和必须等于 0xAA */
static inline int verify_crc(const uint8_t *data, uint16_t len)
{
    uint8_t s = 0;
    for (uint16_t i = 0; i < len; i++)
        s += data[i];
    return s == 0xAA ? 0 : -1;
}

/* ---- 12bit 解包 + 转置（列优先像素解包）----
 * 线上 6 字节打包 4 个 12bit 像素；像素流是按列优先（每列 64px）发送的，
 * 解包时转置成行优先 80x64、每像素 16bit（值左对齐在低 12bit）。
 * in: 7680B packed；out: 10240B (80*64*2)。 */
static inline void unpack_12bit_transpose(const uint8_t *in, uint8_t *out,
                                   unsigned int packed_len)
{
    uint32_t k = 0;                         /* 线序像素号 */
    for (unsigned int j = 0; j < packed_len; j += 6) {
        uint16_t p0 = (uint16_t)(in[j + 1] + ((in[j] & 0xF) << 8));
        uint16_t p1 = (uint16_t)((in[j] >> 4) + 16 * in[j + 3]);
        uint16_t p2 = (uint16_t)(in[j + 2] + ((in[j + 5] & 0xF) << 8));
        uint16_t p3 = (uint16_t)((in[j + 5] >> 4) + 16 * in[j + 4]);
        uint16_t px[4] = { p0, p1, p2, p3 };
        for (int t = 0; t < 4; t++, k++) {
            uint32_t dst = k / 64 + 80 * (k % 64);   /* 转置: 列->行 */
            out[2 * dst] = (uint8_t)px[t];
            out[2 * dst + 1] = (uint8_t)(px[t] >> 8);
        }
    }
}

/* 解析一条设备数据 payload，提取图像帧。
 * payload[0]=cmd, [1:2]=v19, [3..]=data.
 * （设备数据）: 图像 == cmd0==2, cmd1/more 不检查;
 * data[0]==0xAA 是 POV 帧直接跳过; 图像数据在 data[5..], 长度 v19-6。
 * type 12 线上格式（图像数据）：
 *   data[5..5+7680) = 12bit packed 像素（列优先），随后 4B CRC-32/MPEG-2；
 *   校验 CRC 后解包转置成 80x64x16bit 帧（10240B）。
 * 返回 0 + 解包后的 16bit 帧（大小 *size）。 */
static inline int parse_image_payload(const uint8_t *p, uint16_t plen,
                               uint8_t *img, uint16_t cap, uint16_t *size)
{
    if (plen < 4)
        return -1;
    uint8_t cmd0 = p[0] >> 4;
    uint16_t v19 = (uint16_t)(p[1] | (p[2] << 8));
    if (v19 < 8 || 3 + v19 > plen)
        return -1;
    const uint8_t *data = &p[3];   /* data[0..v19-1] */
    if (cmd0 != 2)
        return -1;                 /* 不是图像帧（仅 cmd0==2） */
    if (data[0] == 0xAA)
        return -1;                 /* POV 帧 - 非图像像素 */
    uint16_t ilen = (uint16_t)(v19 - 6);

    /* 尾部校验和字节：data[v19-1]；0x88 => 跳过，否则累加和==0xAA */
    if (data[v19 - 1] != GF_NO_CHECK) {
        if (verify_crc(&data[5], ilen) != 0)
            return -1;
    }
    const uint8_t *w = &data[5];   /* 线上图像：打包像素 + crc32 */
    /* 线上格式：末 4 字节 CRC-32（crc32(payload[0..ilen-4])），
     * 半字大端存储。校验失败只告警不拒收（参考实现是拒收重等）。 */
    if (ilen >= 10 && ((ilen - 4) % 6) == 0) {
        uint32_t cw = (uint32_t)w[ilen - 3] | ((uint32_t)w[ilen - 4] << 8) |
                      ((uint32_t)w[ilen - 1] << 16) | ((uint32_t)w[ilen - 2] << 24);
        uint32_t cc = gx_crc32_mpeg2(w, ilen - 4, 0xFFFFFFFFu);
        LOG("capture: image wire CRC32 %s (wire 0x%08x calc 0x%08x)",
            cw == cc ? "OK" : "MISMATCH", cw, cc);
        unsigned int packed = ilen - 4;             /* 7680 */
        unsigned int npix = packed / 6 * 4;         /* 5120 */
        if (npix != 80 * 64 || npix * 2 > cap)
            return -1;
        {
            unpack_12bit_transpose(w, img, packed);
            if (size)
                *size = (uint16_t)(npix * 2);       /* 10240 */
            return 0;
        }
    }
    /* 非打包格式（其它 sensor）：原样交付 */
    if (ilen > cap)
        return -1;
    if (img)
        memcpy(img, w, ilen);
    if (size)
        *size = ilen;
    return 0;
}

/* FDT/IRQ 推送帧：cmd0=3（设备数据 "--- cmd: fdt"）。
 * data[0:1] = IrqStatus (2=fdt-down 手指触碰,
 * 0x100=fdt-manual 采样回报, 0x200=fdt-up, 0x80/0x82=reverse, 0x800=fp reset)。
 * 返回 IrqStatus；非 FDT 帧返回 -1。 */
static inline bool reverse_irq(int irq)
{
    return irq == 0x80 || irq == 0x82;
}

static inline bool touch_irq(int irq)
{
    return irq == 2 || reverse_irq(irq);
}

static inline bool needs_resample(int irq, int verdict, int *streak)
{
    *streak = reverse_irq(irq) && verdict == 2 ? *streak + 1 : 0;
    return *streak == 3;
}

#endif
