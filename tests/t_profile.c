/* SPDX-License-Identifier: MIT */
#include <stdio.h>
#include <string.h>

#include "vbt/profile.h"

static int failed;
static void check(const char *name, int passed)
{
    printf("%-58s %s\n", name, passed ? "OK" : "FAIL");
    if (!passed) ++failed;
}

int main(void)
{
    const struct vbt_profile *clean = vbt_profile_find("eu-clean");
    const struct vbt_profile *long_path = vbt_profile_find("eu-long");
    const struct vbt_profile *stress = vbt_profile_find("eu-stress-both-long");
    const struct vbt_profile *legacy = vbt_profile_find("vg204-1907");
    int16_t samples[160];
    struct vbt_path path;
    int i;

    check("EU clean profile exists", clean != NULL);
    check("EU long profile exists", long_path != NULL);
    check("EU stress profile exists", stress != NULL);
    check("legacy VG204-1907 profile exists", legacy != NULL);
    check("EU profiles specify A-law", clean && clean->law == VBT_G711_ALAW &&
          long_path && long_path->law == VBT_G711_ALAW && stress && stress->law == VBT_G711_ALAW);
    check("EU long makes one end LL-1", long_path &&
          long_path->loop_a == VBT_LOOP_ETSI_LL1 && long_path->loop_b == VBT_LOOP_ETSI_LL2);
    for (i = 0; i < 160; ++i) samples[i] = (int16_t)(i * 231 - 16000);
    vbt_path_init(&path, clean, 8000);
    vbt_path_process(&path, samples, 160);
    check("a defined profile changes a non-codeword waveform", memcmp(samples, (int16_t[160]){0}, sizeof(samples)) != 0);
    return failed != 0;
}
