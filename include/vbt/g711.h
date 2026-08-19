/* SPDX-License-Identifier: MIT */
#ifndef VBT_G711_H
#define VBT_G711_H

#include <stdint.h>

enum vbt_g711_law {
    VBT_G711_NONE = 0,
    VBT_G711_ALAW = 1,
    VBT_G711_ULAW = 2,
};

uint8_t vbt_g711_alaw_encode(int16_t pcm);
int16_t vbt_g711_alaw_decode(uint8_t code);
uint8_t vbt_g711_ulaw_encode(int16_t pcm);
int16_t vbt_g711_ulaw_decode(uint8_t code);

/* One codec conversion at a line-card/PCM boundary. */
void vbt_g711_roundtrip(int16_t *samples, int count, enum vbt_g711_law law);

/* Apply a chain such as "a", "u", or "aua". Separators are ignored. */
void vbt_g711_transcode(int16_t *samples, int count, const char *chain);

/* Signal-to-error ratio in dB; 999.0 means bit-identical. */
double vbt_g711_snr_db(const int16_t *reference, const int16_t *test, int count);

#endif
