/* SPDX-License-Identifier: MIT */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "vbt/g711.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int failures;

static void check(const char *name, int passed)
{
    printf("%-58s %s\n", name, passed ? "OK" : "FAIL");
    if (!passed) ++failures;
}

static double sine_snr(double peak, enum vbt_g711_law law)
{
    enum { count = 8000 };
    double signal = 0.0;
    double error = 0.0;
    int i;
    for (i = 0; i < count; ++i) {
        int16_t input = (int16_t)lrint(peak * sin(2.0 * M_PI * i / 8.0));
        int16_t output = input;
        vbt_g711_roundtrip(&output, 1, law);
        signal += (double)input * input;
        error += ((double)output - input) * ((double)output - input);
    }
    return 10.0 * log10(signal / error);
}

int main(void)
{
    int code;
    int bad_alaw = 0;
    int bad_ulaw = 0;
    int16_t input[256];
    int16_t one_pass[256];
    int16_t two_pass[256];
    double a_snr;
    double u_snr;
    int i;

    for (code = 0; code < 256; ++code) {
        if (vbt_g711_alaw_encode(vbt_g711_alaw_decode((uint8_t)code)) != (uint8_t)code)
            ++bad_alaw;
        if (code != 0x7F &&
            vbt_g711_ulaw_encode(vbt_g711_ulaw_decode((uint8_t)code)) != (uint8_t)code)
            ++bad_ulaw;
    }
    check("A-law decoded codewords are idempotent", bad_alaw == 0);
    check("mu-law decoded codewords are idempotent except negative zero", bad_ulaw == 0);
    check("A-law full-scale decode is 32256", vbt_g711_alaw_decode(0xAA) == 32256);
    check("mu-law full-scale decode is 32124", vbt_g711_ulaw_decode(0x80) == 32124);

    a_snr = sine_snr(32767.0 * pow(10.0, -20.0 / 20.0), VBT_G711_ALAW);
    u_snr = sine_snr(32767.0 * pow(10.0, -20.0 / 20.0), VBT_G711_ULAW);
    printf("A-law / mu-law 1 kHz SNR at -20 dBFS: %.2f / %.2f dB\n", a_snr, u_snr);
    check("A-law mid-scale SNR is in the expected range", a_snr > 33.0 && a_snr < 42.0);
    check("mu-law mid-scale SNR is in the expected range", u_snr > 33.0 && u_snr < 42.0);

    for (i = 0; i < 256; ++i) input[i] = (int16_t)(i * 251 - 32000);
    memcpy(one_pass, input, sizeof(input));
    memcpy(two_pass, input, sizeof(input));
    vbt_g711_transcode(one_pass, 256, "a");
    vbt_g711_transcode(two_pass, 256, "aa");
    check("a second same-law tandem pass is idempotent", memcmp(one_pass, two_pass, sizeof(input)) == 0);
    vbt_g711_transcode(two_pass, 256, "u");
    check("cross-law conversion changes the decoded sample grid", memcmp(one_pass, two_pass, sizeof(input)) != 0);

    return failures != 0;
}
