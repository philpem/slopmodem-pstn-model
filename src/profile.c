/* SPDX-License-Identifier: MIT */
#include <string.h>

#include "vbt/profile.h"

static const struct vbt_profile profiles[] = {
    { VBT_PROFILE_EU_CLEAN, "eu-clean", VBT_LOOP_ETSI_LL2, VBT_LOOP_ETSI_LL2, VBT_G711_ALAW },
    { VBT_PROFILE_EU_LONG, "eu-long", VBT_LOOP_ETSI_LL1, VBT_LOOP_ETSI_LL2, VBT_G711_ALAW },
    { VBT_PROFILE_EU_STRESS_BOTH_LONG, "eu-stress-both-long", VBT_LOOP_ETSI_LL1, VBT_LOOP_ETSI_LL1, VBT_G711_ALAW },
    { VBT_PROFILE_VG204_1907, "vg204-1907", VBT_LOOP_VG204_1907, VBT_LOOP_NONE, VBT_G711_NONE },
    { VBT_PROFILE_VG204_600R_PROBE, "vg204-600r-probe", VBT_LOOP_VG204_600R_PROBE, VBT_LOOP_NONE, VBT_G711_NONE },
    { VBT_PROFILE_VG204_COMPLEX2_PROBE, "vg204-complex2-probe", VBT_LOOP_VG204_COMPLEX2_PROBE, VBT_LOOP_NONE, VBT_G711_NONE },
};

const struct vbt_profile *vbt_profile_get(enum vbt_profile_id id)
{
    return id >= VBT_PROFILE_EU_CLEAN && id <= VBT_PROFILE_VG204_COMPLEX2_PROBE ? &profiles[id] : NULL;
}

const struct vbt_profile *vbt_profile_find(const char *name)
{
    int i;
    if (!name) return NULL;
    for (i = 0; i <= VBT_PROFILE_VG204_COMPLEX2_PROBE; ++i)
        if (!strcmp(name, profiles[i].name)) return &profiles[i];
    return NULL;
}

void vbt_path_init(struct vbt_path *path, const struct vbt_profile *profile, int rate_hz)
{
    vbt_path_init_tilt(path, profile, rate_hz, 0.0);
}

void vbt_path_init_tilt(struct vbt_path *path, const struct vbt_profile *profile, int rate_hz,
                        double tilt_db)
{
    if (!path) return;
    memset(path, 0, sizeof(*path));
    path->profile = profile;
    if (!profile) return;
    vbt_loop_init_tilt(&path->loop_a, profile->loop_a, rate_hz, tilt_db);
    vbt_loop_init_tilt(&path->loop_b, profile->loop_b, rate_hz, tilt_db);
}

void vbt_path_process(struct vbt_path *path, int16_t *samples, int count)
{
    if (!path || !path->profile || !samples || count <= 0) return;
    vbt_loop_process(&path->loop_a, samples, count);
    vbt_g711_roundtrip(samples, count, path->profile->law);
    vbt_loop_process(&path->loop_b, samples, count);
}
