/* SPDX-License-Identifier: GPL-2.0-or-later
 * cc -O2 -Iinclude tools/test_imgproc.c src/goodix_imgproc.c -lm -o /tmp/test_imgproc
 */
#include <assert.h>
#include <math.h>
#include <string.h>
#include "goodix.h"

const char *gx_state_dir(void) { return "."; }
int gx_state_dir_ensure(void) { return -1; }

int main(void)
{
    static struct goodix_dev d;
    uint8_t out[GF_IMG_MAX / 2];
    struct gx_imgproc_params p = GX_IMGPROC_SIGFM_PARAMS;
    struct gx_imgproc_signal sig;
    d.img_base_valid = 1;
    d.img_w = 80;
    d.img_h = 64;
    assert(gx_imgproc_signal(&d, &p, d.image, &sig) == 0);
    assert(sig.dc == 0 && sig.ridge == 0);
    for (int i = 0; i < GF_IMG_MAX; i++) {
        int mask = i % 2 ? 15 : 255;
        d.image[i] = (i * 131 + i / 7) & mask;
        d.img_base[i] = (i * 43 + i / 13) & mask;
    }
    for (int i = 0; i < 100; i++) {
        d.img_w = i % 2 ? 80 : 112;
        d.img_h = i % 2 ? 64 : 132;
        assert(gx_imgproc_signal(&d, &p, d.image, &sig) == 0);
        assert(isfinite(sig.dc) && sig.ridge > 0);
        assert(gx_imgproc_to8bit(&d, &p, d.image, out) == 0);
#ifdef EXPORT_RESULTS
        fwrite(out, 1, d.img_w * d.img_h, stdout);
        fwrite(&sig, sizeof(sig), 1, stdout);
#endif
    }
#ifndef EXPORT_RESULTS
    d.img_w = 80;
    d.img_h = 64;
    memset(d.image, 0, sizeof(d.image));
    memset(d.img_base, 0, sizeof(d.img_base));
    assert(gx_imgproc_quality(&d, &p, d.image, &sig, 10) == 0);
    /* One hot pixel exceeds the old global threshold. */
    d.image[5200] = 255;
    d.image[5201] = 15;
    assert(gx_imgproc_quality(&d, &p, d.image, &sig, 10) == 0);
    assert(sig.ridge > 10);
    for (int i = 0; i < 80 * 64; i++) {
        d.image[2*i] = (uint8_t)(128 + 60 * sin(i * 0.785398163));
        d.image[2*i+1] = 0;
    }
    assert(gx_imgproc_quality(&d, &p, d.image, &sig, 10) == 1);
    assert(gx_imgproc_quality(&d, &p, d.image, &sig, NAN) == -1);
    d.img_w = 113;
    d.img_h = 132;
    assert(gx_imgproc_signal(&d, &p, d.image, &sig) == -1);
    assert(gx_imgproc_to8bit(&d, &p, d.image, out) == -1);
    d.img_w = 112;
    p.dog_s1 = NAN;
    assert(gx_imgproc_signal(&d, &p, d.image, &sig) == -1);
    p = (struct gx_imgproc_params)GX_IMGPROC_DEFAULT_PARAMS;
    p.baseline = p.flatfield = 0;
    memset(d.image, 255, sizeof(d.image));
    assert(gx_imgproc_to8bit(&d, &p, d.image, out) == 0);
    for (size_t i = 0; i < sizeof(out); i++)
        assert(out[i] == 255);
#endif
    return 0;
}
