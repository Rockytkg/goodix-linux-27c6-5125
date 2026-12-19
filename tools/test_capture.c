/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include "goodix_capture_frame.h"

int main(void)
{
    int streak = 0;
    assert(!needs_resample(0x80, 2, &streak));
    assert(!needs_resample(2, 2, &streak));
    assert(!needs_resample(0x82, 2, &streak));
    assert(!needs_resample(0x80, 3, &streak));
    for (int i = 1; i <= 5; i++)
        assert(needs_resample(0x80, 2, &streak) == (i == 3));

    uint8_t packet[19] = { 0x20 };
    uint8_t out[16] = { 0 };
    uint16_t size = 0;
    for (int n = 0; n < 8; n++) {
        packet[1] = n;
        assert(parse_image_payload(packet, n + 3, out, sizeof(out), &size) < 0);
    }
    packet[1] = 16;
    packet[18] = 0x88;
    assert(parse_image_payload(packet, sizeof(packet), out, sizeof(out), &size) < 0);
    return 0;
}
