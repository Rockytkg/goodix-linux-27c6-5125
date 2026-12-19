/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <string.h>
#include "goodix.h"

int main(void)
{
    int streak = 0;
    assert(!gx_needs_resample(0x80, 2, &streak));
    assert(!gx_needs_resample(2, 2, &streak));
    assert(!gx_needs_resample(0x82, 2, &streak));
    assert(!gx_needs_resample(0x80, 3, &streak));
    for (int i = 1; i <= 5; i++)
        assert(gx_needs_resample(0x80, 2, &streak) == (i == 3));

    uint8_t packet[19] = { 0x20 };
    uint8_t out[16] = { 0 };
    uint16_t size = 0;
    for (int n = 0; n < 8; n++) {
        packet[1] = n;
        assert(gx_parse_image_payload(packet, n + 3, out, sizeof(out), &size) < 0);
    }
    packet[1] = 16;
    packet[18] = 0x88;
    assert(gx_parse_image_payload(packet, sizeof(packet), out, sizeof(out), &size) < 0);
    assert(gx_crc32_mpeg2((const uint8_t *)"123456789", 9, 0xffffffffu) == 0x0376e6e7u);
    uint8_t frame[7680 + 13] = { 0x20, 0x0a, 0x1e };
    uint8_t image[10240];
    uint8_t *tail = frame + 8 + 7680;
    uint32_t crc = gx_crc32_mpeg2(frame + 8, 7680, 0xffffffffu);
    tail[0] = crc >> 8;
    tail[1] = crc;
    tail[2] = crc >> 24;
    tail[3] = crc >> 16;
    tail[4] = GF_NO_CHECK;
    assert(!gx_parse_image_payload(frame, sizeof(frame), image, sizeof(image), &size));
    assert(size == sizeof(image));
    assert(gx_parse_image_payload(frame, sizeof(frame), image, sizeof(image)-1, &size) < 0);
    image[0] = 42;
    frame[9] ^= 1;
    assert(gx_parse_image_payload(frame, sizeof(frame), image, sizeof(image), &size) < 0);
    assert(image[0] == 42);
    return 0;
}
