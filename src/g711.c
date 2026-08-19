/* SPDX-License-Identifier: MIT */
#include <math.h>

#include "vbt/g711.h"

#define VBT_SIGN_BIT 0x80
#define VBT_QUANT_MASK 0x0f
#define VBT_SEG_SHIFT 4
#define VBT_SEG_MASK 0x70

static const short alaw_segments[8] =
    { 0x1F, 0x3F, 0x7F, 0xFF, 0x1FF, 0x3FF, 0x7FF, 0xFFF };
static const short ulaw_segments[8] =
    { 0x3F, 0x7F, 0xFF, 0x1FF, 0x3FF, 0x7FF, 0xFFF, 0x1FFF };

static int segment_search(short value, const short *table)
{
    int i;
    for (i = 0; i < 8; ++i)
        if (value <= table[i]) return i;
    return 8;
}

uint8_t vbt_g711_alaw_encode(int16_t pcm)
{
    short mask;
    int segment;
    uint8_t code;

    pcm = (int16_t)(pcm >> 3);
    if (pcm >= 0) mask = 0xD5;
    else { mask = 0x55; pcm = (int16_t)(-pcm - 1); }
    segment = segment_search(pcm, alaw_segments);
    if (segment >= 8) return (uint8_t)(0x7F ^ mask);
    code = (uint8_t)(segment << VBT_SEG_SHIFT);
    code |= (segment < 2) ? ((pcm >> 1) & VBT_QUANT_MASK)
                          : ((pcm >> segment) & VBT_QUANT_MASK);
    return (uint8_t)(code ^ mask);
}

int16_t vbt_g711_alaw_decode(uint8_t code)
{
    int value;
    int segment;

    code ^= 0x55;
    value = (code & VBT_QUANT_MASK) << 4;
    segment = ((unsigned)code & VBT_SEG_MASK) >> VBT_SEG_SHIFT;
    if (segment == 0) value += 8;
    else if (segment == 1) value += 0x108;
    else { value += 0x108; value <<= segment - 1; }
    return (int16_t)((code & VBT_SIGN_BIT) ? value : -value);
}

uint8_t vbt_g711_ulaw_encode(int16_t pcm)
{
    enum { bias = 0x84, clip = 8159 };
    int mask;
    int segment;
    uint8_t code;

    pcm = (int16_t)(pcm >> 2);
    if (pcm < 0) { pcm = (int16_t)-pcm; mask = 0x7F; }
    else mask = 0xFF;
    if (pcm > clip) pcm = clip;
    pcm = (int16_t)(pcm + bias / 4);
    segment = segment_search(pcm, ulaw_segments);
    if (segment >= 8) return (uint8_t)(0x7F ^ mask);
    code = (uint8_t)((segment << 4) | ((pcm >> (segment + 1)) & 0xF));
    return (uint8_t)(code ^ mask);
}

int16_t vbt_g711_ulaw_decode(uint8_t code)
{
    enum { bias = 0x84 };
    int value;

    code = (uint8_t)~code;
    value = ((code & VBT_QUANT_MASK) << 3) + bias;
    value <<= ((unsigned)code & VBT_SEG_MASK) >> VBT_SEG_SHIFT;
    return (int16_t)((code & VBT_SIGN_BIT) ? (bias - value) : (value - bias));
}

void vbt_g711_roundtrip(int16_t *samples, int count, enum vbt_g711_law law)
{
    int i;
    if (!samples || count <= 0) return;
    for (i = 0; i < count; ++i) {
        if (law == VBT_G711_ALAW)
            samples[i] = vbt_g711_alaw_decode(vbt_g711_alaw_encode(samples[i]));
        else if (law == VBT_G711_ULAW)
            samples[i] = vbt_g711_ulaw_decode(vbt_g711_ulaw_encode(samples[i]));
    }
}

void vbt_g711_transcode(int16_t *samples, int count, const char *chain)
{
    const char *p;
    if (!samples || count <= 0 || !chain) return;
    for (p = chain; *p; ++p) {
        if (*p == 'a' || *p == 'A') vbt_g711_roundtrip(samples, count, VBT_G711_ALAW);
        if (*p == 'u' || *p == 'U') vbt_g711_roundtrip(samples, count, VBT_G711_ULAW);
    }
}

double vbt_g711_snr_db(const int16_t *reference, const int16_t *test, int count)
{
    double signal = 0.0;
    double error = 0.0;
    int i;
    if (!reference || !test || count <= 0) return -999.0;
    for (i = 0; i < count; ++i) {
        double r = reference[i];
        double e = (double)test[i] - r;
        signal += r * r;
        error += e * e;
    }
    if (error == 0.0) return 999.0;
    if (signal == 0.0) return -999.0;
    return 10.0 * log10(signal / error);
}
