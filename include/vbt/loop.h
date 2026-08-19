/* SPDX-License-Identifier: MIT */
#ifndef VBT_LOOP_H
#define VBT_LOOP_H

#include <stdint.h>

/* V.56bis Annex A ETSI 0.5 mm unloaded local loops. */
enum vbt_loop_model {
    VBT_LOOP_NONE = 0,
    VBT_LOOP_ETSI_LL1,
    VBT_LOOP_ETSI_LL2,
    VBT_LOOP_VG204_1907,
    VBT_LOOP_VG204_600R_PROBE,
    VBT_LOOP_VG204_COMPLEX2_PROBE,
};

enum { VBT_LOOP_TAPS = 129 };

struct vbt_loop {
    double h[VBT_LOOP_TAPS];
    double history[VBT_LOOP_TAPS];
    int position;
    int rate_hz;
    enum vbt_loop_model model;
};

const char *vbt_loop_name(enum vbt_loop_model model);
void vbt_loop_init(struct vbt_loop *loop, enum vbt_loop_model model, int rate_hz);
void vbt_loop_init_tilt(struct vbt_loop *loop, enum vbt_loop_model model, int rate_hz,
                        double tilt_db);
void vbt_loop_process(struct vbt_loop *loop, int16_t *samples, int count);

/* Target attenuation relative to the 1 kHz loop reference, not the realised
 * finite-FIR response. This lets test code distinguish source data from the
 * deliberate 129-tap approximation. */
double vbt_loop_target_db(enum vbt_loop_model model, double frequency_hz);
double vbt_loop_response_db(const struct vbt_loop *loop, double frequency_hz);

#endif
