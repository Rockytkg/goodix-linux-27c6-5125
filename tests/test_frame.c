/* SPDX-License-Identifier: GPL-2.0-or-later */
#include <assert.h>
#include <string.h>
#include "goodix.h"

static uint8_t wire[MAX_FRAME];
static size_t sent, consumed;

int gx_usb_write(struct goodix_dev *d, const uint8_t *b, size_t n)
{
    (void)d;
    assert(n == 64 && sent + n <= sizeof(wire));
    memcpy(wire + sent, b, n);
    sent += n;
    return (int)n;
}

int gx_usb_read(struct goodix_dev *d, uint8_t *b, size_t cap, int tmo)
{
    (void)d;
    assert(cap == 64 && tmo > 0 && tmo <= 100);
    if (consumed == sent)
        return 0;
    memcpy(b, wire + consumed, cap);
    consumed += cap;
    return (int)cap;
}

int main(void)
{
    uint8_t frame[MAX_FRAME], data[MAX_FRAME] = { 1, 2, 3 };
    uint16_t len;
    assert(gx_send_cmd_frame(NULL, 2, data, UINT16_MAX) < 0);
    assert(gx_send_tls_frame(NULL, data, UINT16_MAX) < 0);
    assert(gx_send_cmd_frame(NULL, 2, NULL, 3) < 0);
    assert(!sent);

    assert(!gx_send_cmd_frame(NULL, 2, data, 3));
    const uint8_t expected[] = {0xa0, 7, 0, 0xa7, 2, 4, 0, 1, 2, 3, 0x9e};
    assert(sent == 64 && !memcmp(wire, expected, sizeof(expected)));
    memset(frame, 0xff, sizeof(frame));
    assert(!gx_read_frame(NULL, frame, &len, 100));
    assert(len == sizeof(expected) && frame[len] == 0xff);

    sent = consumed = 0;
    data[MAX_FRAME - 5] = 42;
    assert(!gx_send_tls_frame(NULL, data, MAX_FRAME - 4));
    assert(!gx_read_frame(NULL, frame, &len, 100));
    assert(len == MAX_FRAME && !memcmp(frame + 4, data, len - 4));

    /* 只收到首包，后续 USB 读取始终返回零字节。 */
    consumed = 0;
    sent = 64;
    assert(gx_read_frame(NULL, frame, &len, 5) < 0 && len == 0);
    return 0;
}
