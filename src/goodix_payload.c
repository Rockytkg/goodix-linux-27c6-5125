/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <string.h>
#include "goodix.h"

/* CRC-32/MPEG-2, polynomial 0x04c11db7, MSB first. */
static const uint32_t crc_tab[256] = {
    0x00000000u, 0x04c11db7u, 0x09823b6eu, 0x0d4326d9u, 0x130476dcu, 0x17c56b6bu,
    0x1a864db2u, 0x1e475005u, 0x2608edb8u, 0x22c9f00fu, 0x2f8ad6d6u, 0x2b4bcb61u,
    0x350c9b64u, 0x31cd86d3u, 0x3c8ea00au, 0x384fbdbdu, 0x4c11db70u, 0x48d0c6c7u,
    0x4593e01eu, 0x4152fda9u, 0x5f15adacu, 0x5bd4b01bu, 0x569796c2u, 0x52568b75u,
    0x6a1936c8u, 0x6ed82b7fu, 0x639b0da6u, 0x675a1011u, 0x791d4014u, 0x7ddc5da3u,
    0x709f7b7au, 0x745e66cdu, 0x9823b6e0u, 0x9ce2ab57u, 0x91a18d8eu, 0x95609039u,
    0x8b27c03cu, 0x8fe6dd8bu, 0x82a5fb52u, 0x8664e6e5u, 0xbe2b5b58u, 0xbaea46efu,
    0xb7a96036u, 0xb3687d81u, 0xad2f2d84u, 0xa9ee3033u, 0xa4ad16eau, 0xa06c0b5du,
    0xd4326d90u, 0xd0f37027u, 0xddb056feu, 0xd9714b49u, 0xc7361b4cu, 0xc3f706fbu,
    0xceb42022u, 0xca753d95u, 0xf23a8028u, 0xf6fb9d9fu, 0xfbb8bb46u, 0xff79a6f1u,
    0xe13ef6f4u, 0xe5ffeb43u, 0xe8bccd9au, 0xec7dd02du, 0x34867077u, 0x30476dc0u,
    0x3d044b19u, 0x39c556aeu, 0x278206abu, 0x23431b1cu, 0x2e003dc5u, 0x2ac12072u,
    0x128e9dcfu, 0x164f8078u, 0x1b0ca6a1u, 0x1fcdbb16u, 0x018aeb13u, 0x054bf6a4u,
    0x0808d07du, 0x0cc9cdcau, 0x7897ab07u, 0x7c56b6b0u, 0x71159069u, 0x75d48ddeu,
    0x6b93dddbu, 0x6f52c06cu, 0x6211e6b5u, 0x66d0fb02u, 0x5e9f46bfu, 0x5a5e5b08u,
    0x571d7dd1u, 0x53dc6066u, 0x4d9b3063u, 0x495a2dd4u, 0x44190b0du, 0x40d816bau,
    0xaca5c697u, 0xa864db20u, 0xa527fdf9u, 0xa1e6e04eu, 0xbfa1b04bu, 0xbb60adfcu,
    0xb6238b25u, 0xb2e29692u, 0x8aad2b2fu, 0x8e6c3698u, 0x832f1041u, 0x87ee0df6u,
    0x99a95df3u, 0x9d684044u, 0x902b669du, 0x94ea7b2au, 0xe0b41de7u, 0xe4750050u,
    0xe9362689u, 0xedf73b3eu, 0xf3b06b3bu, 0xf771768cu, 0xfa325055u, 0xfef34de2u,
    0xc6bcf05fu, 0xc27dede8u, 0xcf3ecb31u, 0xcbffd686u, 0xd5b88683u, 0xd1799b34u,
    0xdc3abdedu, 0xd8fba05au, 0x690ce0eeu, 0x6dcdfd59u, 0x608edb80u, 0x644fc637u,
    0x7a089632u, 0x7ec98b85u, 0x738aad5cu, 0x774bb0ebu, 0x4f040d56u, 0x4bc510e1u,
    0x46863638u, 0x42472b8fu, 0x5c007b8au, 0x58c1663du, 0x558240e4u, 0x51435d53u,
    0x251d3b9eu, 0x21dc2629u, 0x2c9f00f0u, 0x285e1d47u, 0x36194d42u, 0x32d850f5u,
    0x3f9b762cu, 0x3b5a6b9bu, 0x0315d626u, 0x07d4cb91u, 0x0a97ed48u, 0x0e56f0ffu,
    0x1011a0fau, 0x14d0bd4du, 0x19939b94u, 0x1d528623u, 0xf12f560eu, 0xf5ee4bb9u,
    0xf8ad6d60u, 0xfc6c70d7u, 0xe22b20d2u, 0xe6ea3d65u, 0xeba91bbcu, 0xef68060bu,
    0xd727bbb6u, 0xd3e6a601u, 0xdea580d8u, 0xda649d6fu, 0xc423cd6au, 0xc0e2d0ddu,
    0xcda1f604u, 0xc960ebb3u, 0xbd3e8d7eu, 0xb9ff90c9u, 0xb4bcb610u, 0xb07daba7u,
    0xae3afba2u, 0xaafbe615u, 0xa7b8c0ccu, 0xa379dd7bu, 0x9b3660c6u, 0x9ff77d71u,
    0x92b45ba8u, 0x9675461fu, 0x8832161au, 0x8cf30badu, 0x81b02d74u, 0x857130c3u,
    0x5d8a9099u, 0x594b8d2eu, 0x5408abf7u, 0x50c9b640u, 0x4e8ee645u, 0x4a4ffbf2u,
    0x470cdd2bu, 0x43cdc09cu, 0x7b827d21u, 0x7f436096u, 0x7200464fu, 0x76c15bf8u,
    0x68860bfdu, 0x6c47164au, 0x61043093u, 0x65c52d24u, 0x119b4be9u, 0x155a565eu,
    0x18197087u, 0x1cd86d30u, 0x029f3d35u, 0x065e2082u, 0x0b1d065bu, 0x0fdc1becu,
    0x3793a651u, 0x3352bbe6u, 0x3e119d3fu, 0x3ad08088u, 0x2497d08du, 0x2056cd3au,
    0x2d15ebe3u, 0x29d4f654u, 0xc5a92679u, 0xc1683bceu, 0xcc2b1d17u, 0xc8ea00a0u,
    0xd6ad50a5u, 0xd26c4d12u, 0xdf2f6bcbu, 0xdbee767cu, 0xe3a1cbc1u, 0xe760d676u,
    0xea23f0afu, 0xeee2ed18u, 0xf0a5bd1du, 0xf464a0aau, 0xf9278673u, 0xfde69bc4u,
    0x89b8fd09u, 0x8d79e0beu, 0x803ac667u, 0x84fbdbd0u, 0x9abc8bd5u, 0x9e7d9662u,
    0x933eb0bbu, 0x97ffad0cu, 0xafb010b1u, 0xab710d06u, 0xa6322bdfu, 0xa2f33668u,
    0xbcb4666du, 0xb8757bdau, 0xb5365d03u, 0xb1f740b4u,
};

/* 以 crc 为初值（通常 0xFFFFFFFFu）对 data 计算 CRC-32/MPEG-2，返回当前值。
 * 无最终异或：结果可直接与存储值比较。 */
uint32_t gx_crc32_mpeg2(const uint8_t *data, size_t len, uint32_t crc)
{
    for (size_t i = 0; i < len; i++)
        crc = (crc << 8) ^ crc_tab[(uint8_t)(data[i] ^ (crc >> 24))];
    return crc;
}

/* CRC 校验：数据字节累加和必须等于 0xAA */
static inline int verify_sum(const uint8_t *data, uint16_t len)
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

/* 图像载荷由 3 字节命令头、5 字节元数据、像素、CRC 和校验字节组成。 */
int gx_parse_image_payload(const uint8_t *p, uint16_t plen,
                               uint8_t *img, uint16_t cap, uint16_t *size)
{
    if (!p || plen < 4)
        return -1;
    uint8_t cmd0 = p[0] >> 4;
    uint16_t data_len = (uint16_t)(p[1] | (p[2] << 8));
    if (data_len < 8 || 3 + data_len > plen)
        return -1;
    const uint8_t *data = &p[3];   /* data[0..data_len-1] */
    if (cmd0 != 2)
        return -1;                 /* 不是图像帧（仅 cmd0==2） */
    if (data[0] == 0xAA)
        return -1;                 /* POV 帧 - 非图像像素 */
    uint16_t ilen = (uint16_t)(data_len - 6);

    /* 尾部校验和字节：data[data_len-1]；0x88 => 跳过，否则累加和==0xAA */
    if (data[data_len - 1] != GF_NO_CHECK) {
        if (verify_sum(&data[5], ilen) != 0)
            return -1;
    }
    const uint8_t *w = &data[5];   /* 线上图像：打包像素 + crc32 */
    enum { pixels = 80 * 64, packed = pixels * 3 / 2 };
    if (!img || ilen != packed + 4 || cap < pixels * 2)
        return -1;
    const uint8_t *tail = w + packed;
    uint32_t wire = tail[1] | ((uint32_t)tail[0] << 8) |
                    ((uint32_t)tail[3] << 16) | ((uint32_t)tail[2] << 24);
    if (wire != gx_crc32_mpeg2(w, packed, 0xffffffffu))
        return -1;
    unpack_12bit_transpose(w, img, packed);
    if (size)
        *size = pixels * 2;
    return 0;
}

/* 0x80 和 0x82 表示反向触碰。 */
bool gx_reverse_irq(int irq)
{
    return irq == 0x80 || irq == 0x82;
}

bool gx_touch_irq(int irq)
{
    return irq == 2 || gx_reverse_irq(irq);
}

bool gx_needs_resample(int irq, int verdict, int *streak)
{
    *streak = gx_reverse_irq(irq) && verdict == 2 ? *streak + 1 : 0;
    return *streak == 3;
}
