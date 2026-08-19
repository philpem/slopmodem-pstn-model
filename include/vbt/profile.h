/* SPDX-License-Identifier: MIT */
#ifndef VBT_PROFILE_H
#define VBT_PROFILE_H

#include <stdint.h>

#include "vbt/g711.h"
#include "vbt/loop.h"

/* These profiles deliberately contain only components whose response has been
 * specified in this repository.  They are not claims to reproduce every
 * line-card filter, impedance transformation, echo path, or noise source. */
enum vbt_profile_id {
    VBT_PROFILE_EU_CLEAN = 0,
    VBT_PROFILE_EU_LONG,
    VBT_PROFILE_EU_STRESS_BOTH_LONG,
    VBT_PROFILE_VG204_1907,
    VBT_PROFILE_VG204_600R_PROBE,
    VBT_PROFILE_VG204_COMPLEX2_PROBE,
};

struct vbt_profile {
    enum vbt_profile_id id;
    const char *name;
    enum vbt_loop_model loop_a;
    enum vbt_loop_model loop_b;
    enum vbt_g711_law law;
};

struct vbt_path {
    struct vbt_loop loop_a;
    struct vbt_loop loop_b;
    const struct vbt_profile *profile;
};

const struct vbt_profile *vbt_profile_find(const char *name);
const struct vbt_profile *vbt_profile_get(enum vbt_profile_id id);
void vbt_path_init(struct vbt_path *path, const struct vbt_profile *profile, int rate_hz);
void vbt_path_init_tilt(struct vbt_path *path, const struct vbt_profile *profile, int rate_hz,
                        double tilt_db);
void vbt_path_process(struct vbt_path *path, int16_t *samples, int count);

#endif
