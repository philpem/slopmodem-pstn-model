/* SPDX-License-Identifier: MIT */
#include <math.h>
#include <stdio.h>

#include "vbt/loop.h"

static int failed;
static void check(const char *name, int passed)
{
    printf("%-58s %s\n", name, passed ? "OK" : "FAIL");
    if (!passed) ++failed;
}

int main(void)
{
    struct vbt_loop ll1;
    struct vbt_loop ll2;
    struct vbt_loop vg204;
    struct vbt_loop tilted;
    double ll1_1k;
    double ll1_34;
    double ll2_1k;
    double ll2_34;

    vbt_loop_init(&ll1, VBT_LOOP_ETSI_LL1, 8000);
    vbt_loop_init(&ll2, VBT_LOOP_ETSI_LL2, 8000);
    ll1_1k = vbt_loop_response_db(&ll1, 1000);
    ll1_34 = vbt_loop_response_db(&ll1, 3400);
    ll2_1k = vbt_loop_response_db(&ll2, 1000);
    ll2_34 = vbt_loop_response_db(&ll2, 3400);
    printf("LL1 relative 1k/3.4k: %.2f / %.2f dB\n", ll1_1k, ll1_34);
    printf("LL2 relative 1k/3.4k: %.2f / %.2f dB\n", ll2_1k, ll2_34);
    check("LL-1 target has 4.62 dB extra 3.4 kHz loss",
          fabs((ll1_34 - ll1_1k) + 4.62) < 0.6);
    check("LL-2 target has 0.92 dB extra 3.4 kHz loss",
          fabs((ll2_34 - ll2_1k) + 0.92) < 0.4);
    check("long LL-1 is materially steeper than LL-2",
          (ll1_34 - ll1_1k) < (ll2_34 - ll2_1k) - 2.5);
    check("ETSI tables retain their documented names",
          vbt_loop_target_db(VBT_LOOP_ETSI_LL1, 3400) < -4.5 &&
          vbt_loop_target_db(VBT_LOOP_ETSI_LL2, 3400) < -0.8);

    /* The endpoint data starts at 150 Hz.  Holding that endpoint below the
     * first measurement is intentional: assuming an invented 0 dB DC point
     * materially changes the finite FIR. */
    check("VG204 low-frequency endpoint is held below 150 Hz",
          fabs(vbt_loop_target_db(VBT_LOOP_VG204_COMPLEX2_PROBE, 0) + 15.10) < .01 &&
          fabs(vbt_loop_target_db(VBT_LOOP_VG204_COMPLEX2_PROBE, 150) + 15.10) < .01);
    check("VG204 complex2 data preserves its measured 3.0 kHz loss",
          fabs(vbt_loop_target_db(VBT_LOOP_VG204_COMPLEX2_PROBE, 3000) + 3.34) < .01);
    vbt_loop_init(&vg204, VBT_LOOP_VG204_COMPLEX2_PROBE, 8000);
    check("VG204 complex2 FIR retains its measured high-frequency roll-off",
          vbt_loop_response_db(&vg204, 3450) < vbt_loop_response_db(&vg204, 1500) - 3.5);
    check("legacy VG204-1907 profile retains its 3.4 kHz corner",
          fabs(vbt_loop_target_db(VBT_LOOP_VG204_1907, 3400) + 6.2) < .01);
    vbt_loop_init_tilt(&tilted, VBT_LOOP_VG204_COMPLEX2_PROBE, 8000, -3.0);
    check("channel tilt changes the high voiceband response",
          vbt_loop_response_db(&tilted, 3000) < vbt_loop_response_db(&vg204, 3000) - 2.0);
    return failed != 0;
}
