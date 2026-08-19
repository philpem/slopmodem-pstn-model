/* Test the test-only loss primitive through its real implementation, rather
 * than a second copy of its state machine. */
#define main vbt_chanshim_unused_main
#include "../tools/vbt_chanshim.c"
#undef main

static int failures;

static void check(const char *name, int ok)
{
    printf("%-62s %s\n", name, ok ? "OK" : "FAIL");
    if (!ok) ++failures;
}

static int erased(const int16_t *samples, int count)
{
    int i;
    for (i = 0; i < count; ++i)
        if (samples[i] != 0) return 0;
    return 1;
}

int main(void)
{
    enum { trials = 200000, count = 8 };
    int16_t samples[count];
    struct loss_burst state = { 0 };
    uint64_t rng = UINT64_C(0x1020304050607080);
    int i, drops = 0, runs = 0, run_total = 0, run = 0;

    for (i = 0; i < count; ++i) samples[i] = 1000;
    check("zero loss leaves a frame intact",
          !apply_loss(samples, count, 0.0, 5.0, &rng, &state) &&
          !erased(samples, count));

    for (i = 0; i < count; ++i) samples[i] = 1000;
    check("unit loss erases a complete frame",
          apply_loss(samples, count, 1.0, 5.0, &rng, &state) &&
          erased(samples, count));

    /* CHAN_BURST=1 must consume exactly the same RNG sequence as the old
     * `rng_uniform() < CHAN_LOSS` implementation. */
    {
        uint64_t actual = UINT64_C(0x5566778899aabbcc);
        uint64_t legacy = actual;
        int compatible = 1;
        memset(&state, 0, sizeof(state));
        for (i = 0; i < 2000; ++i) {
            int expected = rng_uniform(&legacy) < 0.123;
            int got;
            int j;
            for (j = 0; j < count; ++j) samples[j] = 1000;
            got = apply_loss(samples, count, 0.123, 1.0, &actual, &state);
            if (got != expected || erased(samples, count) != expected) {
                compatible = 0;
                break;
            }
        }
        check("burst=1 is PRNG-compatible with independent legacy loss",
              compatible && actual == legacy);
    }

    memset(&state, 0, sizeof(state));
    rng = UINT64_C(0x1020304050607080);
    for (i = 0; i < trials; ++i) {
        int j;
        int dropped;
        for (j = 0; j < count; ++j) samples[j] = 1000;
        dropped = apply_loss(samples, count, 0.01, 5.0, &rng, &state);
        drops += dropped;
        if (dropped) {
            ++run;
        } else if (run) {
            ++runs;
            run_total += run;
            run = 0;
        }
    }
    if (run) { ++runs; run_total += run; }
    printf("burst sample: %d/%d erased (%.3f%%), mean run %.3f frames\n",
           drops, trials, 100.0 * drops / trials,
           runs ? (double)run_total / runs : 0.0);
    check("burst loss retains the requested long-run probability",
          drops > 1600 && drops < 2400);
    check("burst loss retains the requested mean erased-run length",
          runs && run_total / (double)runs > 4.0 && run_total / (double)runs < 6.0);

    {
        int16_t original[count];
        struct smooth_drift drift = { 0.0, 0, 0 };
        int changed = 0;
        int frame;
        for (i = 0; i < count; ++i) original[i] = (int16_t)(i * 100);
        memcpy(samples, original, sizeof(samples));
        apply_smooth_drift(samples, count, 0.0, &drift);
        check("zero smooth clock offset leaves samples unchanged",
              !memcmp(samples, original, sizeof(samples)));

        /* A deliberately large offset makes a short test observable.  Its
         * state remains fractional and bounded at every frame boundary. */
        memset(&drift, 0, sizeof(drift));
        for (frame = 0; frame < 100; ++frame) {
            for (i = 0; i < count; ++i)
                samples[i] = (int16_t)(frame * 1000 + i * 10);
            apply_smooth_drift(samples, count, 1000.0, &drift);
            if (frame > 3 && samples[0] != (int16_t)(frame * 1000)) changed = 1;
        }
        check("smooth clock offset changes the continuous sample phase", changed);
        check("smooth clock phase remains bounded", drift.phase > -1.0 && drift.phase < 1.0);
    }

    return failures != 0;
}
