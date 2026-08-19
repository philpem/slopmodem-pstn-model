/* SPDX-License-Identifier: MIT */
#include <math.h>
#include <string.h>

#include "vbt/loop.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum { grid_points = 512, fft_points = 2 * grid_points - 2 };

struct curve {
    const double *frequency;
    const double *loss_db;
    int count;
    const char *name;
};

/* Transfer gain relative to 1 kHz.  V.56bis publishes LL-1/LL-2 as
 * attenuation distortion, so their signs are reversed here.  The VG204
 * measurements already are transfer gains.  Keeping one internal convention
 * is vital: passing an attenuation as a gain turns a lossy endpoint into an
 * amplifier.
 *
 * The 1 kHz absolute losses (4.7 dB and 1.8 dB) are level-plan properties,
 * not applied here: an attenuation-only FIR must not silently choose an NTP
 * level. */
static const double ll1_f[] = { 0, 300, 600, 1000, 1600, 2400, 3000, 3400, 4000 };
static const double ll1_d[] = { 0, .74, .51, 0, -1.04, -2.64, -3.85, -4.62, -5.74 };
static const double ll2_f[] = { 0, 300, 600, 1000, 1600, 2400, 3000, 3400, 4000 };
static const double ll2_d[] = { 0, .09, .07, 0, -.15, -.44, -.72, -.92, -1.26 };
/* Finding 1907's original spectrum-by-eye fit.  Retained only to replay old
 * bench work; new tests should select a measured probe profile. */
static const double vg1907_f[] = {0,300,3000,3300,3400,3700,3900,4000};
static const double vg1907_d[] = {0,0,0,0,-6.2,-15.5,-33.6,-40.0};
static const double vg_f[] = {150,300,450,600,750,1050,1350,1500,1650,1950,2100,2250,2550,2700,2850,3000,3150,3300,3450,3600,3750,4000};
static const double vg600_d[] = {-15.58,-.99,-.29,.04,0,.01,-.04,0,-.07,-.08,-.11,-.12,-.25,-.39,-.49,-.72,-.75,-1.16,-2.14,-5.94,-13.71,-26.66};
static const double vgcx_d[] = {-15.10,-.65,-.08,.17,0,-.28,-.70,-.82,-1.09,-1.50,-1.71,-1.91,-2.40,-2.70,-2.96,-3.34,-3.51,-4.08,-5.16,-9.12,-17.06,-30.29};

static const struct curve curves[] = {
    { NULL, NULL, 0, "none" },
    { ll1_f, ll1_d, (int)(sizeof(ll1_f) / sizeof(ll1_f[0])), "etsi-ll1" },
    { ll2_f, ll2_d, (int)(sizeof(ll2_f) / sizeof(ll2_f[0])), "etsi-ll2" },
    { vg1907_f, vg1907_d, (int)(sizeof(vg1907_f) / sizeof(vg1907_f[0])), "vg204-1907" },
    { vg_f, vg600_d, (int)(sizeof(vg_f) / sizeof(vg_f[0])), "vg204-600r-probe" },
    { vg_f, vgcx_d, (int)(sizeof(vg_f) / sizeof(vg_f[0])), "vg204-complex2-probe" },
};

static const struct curve *curve_for(enum vbt_loop_model model)
{
    return model > VBT_LOOP_NONE && model <= VBT_LOOP_VG204_COMPLEX2_PROBE ? &curves[model] : &curves[0];
}

static double tilt_at(double frequency, double tilt_db)
{
    if (frequency <= 300.0) return 0.0;
    if (frequency >= 3400.0) return tilt_db;
    return tilt_db * (frequency - 300.0) / 3100.0;
}

static double interpolate(const struct curve *curve, double frequency, double tilt_db)
{
    int i;
    /* Match the documented Python compatibility behaviour: below the first
     * measured point, hold that point rather than inventing a DC passband.
     * For the VG204 data this is material -- a 0 dB DC endpoint followed by
     * -15 dB at 150 Hz rings across the complete finite FIR. */
    if (!curve->count) return 0.0;
    if (frequency <= curve->frequency[0]) return curve->loss_db[0] + tilt_at(curve->frequency[0], tilt_db);
    if (frequency >= curve->frequency[curve->count - 1])
        return curve->loss_db[curve->count - 1] + tilt_at(curve->frequency[curve->count - 1], tilt_db);
    for (i = 1; i < curve->count; ++i) {
        if (frequency <= curve->frequency[i]) {
            double t = (frequency - curve->frequency[i - 1]) /
                       (curve->frequency[i] - curve->frequency[i - 1]);
            double lower = curve->loss_db[i - 1] + tilt_at(curve->frequency[i - 1], tilt_db);
            double upper = curve->loss_db[i] + tilt_at(curve->frequency[i], tilt_db);
            return lower + t * (upper - lower);
        }
    }
    return curve->loss_db[curve->count - 1] + tilt_at(curve->frequency[curve->count - 1], tilt_db);
}

const char *vbt_loop_name(enum vbt_loop_model model)
{
    return curve_for(model)->name;
}

double vbt_loop_target_db(enum vbt_loop_model model, double frequency_hz)
{
    return interpolate(curve_for(model), frequency_hz, 0.0);
}

void vbt_loop_init(struct vbt_loop *loop, enum vbt_loop_model model, int rate_hz)
{
    vbt_loop_init_tilt(loop, model, rate_hz, 0.0);
}

void vbt_loop_init_tilt(struct vbt_loop *loop, enum vbt_loop_model model, int rate_hz,
                        double tilt_db)
{
    double magnitude[grid_points];
    const int half = VBT_LOOP_TAPS / 2;
    int k;
    int n;

    memset(loop, 0, sizeof(*loop));
    loop->rate_hz = rate_hz > 0 ? rate_hz : 8000;
    loop->model = model;
    for (k = 0; k < grid_points; ++k) {
        double f = (double)k * (loop->rate_hz / 2.0) / (grid_points - 1);
        magnitude[k] = pow(10.0, interpolate(curve_for(model), f, tilt_db) / 20.0);
    }
    for (n = -half; n <= half; ++n) {
        double accumulator = magnitude[0];
        for (k = 1; k < grid_points - 1; ++k)
            accumulator += 2.0 * magnitude[k] * cos(2.0 * M_PI * k * n / fft_points);
        accumulator += magnitude[grid_points - 1] * cos(M_PI * n);
        loop->h[n + half] = accumulator / fft_points;
    }
    /* The bounded FIR approximates the tabulated magnitude.  The Hann window
     * controls truncation ripple; its response is verified in t_loop. */
    for (k = 0; k < VBT_LOOP_TAPS; ++k)
        loop->h[k] *= 0.5 - 0.5 * cos(2.0 * M_PI * k / (VBT_LOOP_TAPS - 1));
}

void vbt_loop_process(struct vbt_loop *loop, int16_t *samples, int count)
{
    int i;
    if (!loop || !samples || count <= 0 || loop->model == VBT_LOOP_NONE) return;
    for (i = 0; i < count; ++i) {
        double accumulator = 0.0;
        int tap;
        int index = loop->position;
        loop->history[index] = samples[i];
        for (tap = 0; tap < VBT_LOOP_TAPS; ++tap) {
            accumulator += loop->h[tap] * loop->history[index];
            if (--index < 0) index = VBT_LOOP_TAPS - 1;
        }
        if (++loop->position == VBT_LOOP_TAPS) loop->position = 0;
        if (accumulator > 32767.0) accumulator = 32767.0;
        if (accumulator < -32768.0) accumulator = -32768.0;
        samples[i] = (int16_t)lrint(accumulator);
    }
}

double vbt_loop_response_db(const struct vbt_loop *loop, double frequency_hz)
{
    double real = 0.0;
    double imaginary = 0.0;
    int tap;
    if (!loop || loop->rate_hz <= 0) return -999.0;
    for (tap = 0; tap < VBT_LOOP_TAPS; ++tap) {
        double phase = 2.0 * M_PI * frequency_hz * tap / loop->rate_hz;
        real += loop->h[tap] * cos(phase);
        imaginary -= loop->h[tap] * sin(phase);
    }
    return 20.0 * log10(sqrt(real * real + imaginary * imaginary));
}
