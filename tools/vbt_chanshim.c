/* SPDX-License-Identifier: MIT */
#define _POSIX_C_SOURCE 200112L
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#include "vbt/profile.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum { frame_samples = 160, frame_bytes = 324, payload_bytes = 320 };

static int read_exact(int fd, void *buffer, size_t count)
{
    unsigned char *p = buffer;
    while (count) {
        ssize_t got = read(fd, p, count);
        if (got == 0) return 0;
        if (got < 0) { if (errno == EINTR) continue; return -1; }
        p += got; count -= (size_t)got;
    }
    return 1;
}

static int write_exact(int fd, const void *buffer, size_t count)
{
    const unsigned char *p = buffer;
    while (count) {
        ssize_t put = write(fd, p, count);
        if (put < 0) { if (errno == EINTR) continue; return -1; }
        p += put; count -= (size_t)put;
    }
    return 0;
}

static int compare_double(const void *left, const void *right)
{
    const double a = *(const double *)left;
    const double b = *(const double *)right;
    return a < b ? -1 : a > b;
}

static double elapsed_ms(const struct timespec *then, const struct timespec *now)
{
    return (now->tv_sec - then->tv_sec) * 1000.0 +
           (now->tv_nsec - then->tv_nsec) / 1000000.0;
}

static int delay_samples(void)
{
    const char *value = getenv("CHAN_DELAY_MS");
    double ms = value ? strtod(value, NULL) : 70.0;
    if (ms < 0.0) ms = 0.0;
    return (int)(8000.0 * ms / 1000.0);
}

static void apply_delay(int16_t *samples, int count, int16_t *buffer,
                        int buffer_count, int *position)
{
    int i;
    if (!buffer || buffer_count <= 0) return;
    for (i = 0; i < count; ++i) {
        int p = *position;
        int16_t delayed = buffer[p];
        buffer[p] = samples[i];
        if (++p == buffer_count) p = 0;
        *position = p;
        samples[i] = delayed;
    }
}

/* This is deliberately a local, specified generator rather than rand(3):
 * stress runs must be repeatable across libc versions.  It need not duplicate
 * NumPy's generator bit-for-bit; channel parameters describe a distribution. */
static uint64_t rng_next(uint64_t *state)
{
    uint64_t x = *state ? *state : UINT64_C(0x9e3779b97f4a7c15);
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    *state = x;
    return x * UINT64_C(2685821657736338717);
}

static double rng_uniform(uint64_t *state)
{
    return (rng_next(state) >> 11) * (1.0 / 9007199254740992.0);
}

static double rng_normal(uint64_t *state)
{
    double u;
    double v;
    do { u = rng_uniform(state); } while (u == 0.0);
    v = rng_uniform(state);
    return sqrt(-2.0 * log(u)) * cos(2.0 * M_PI * v);
}

static void apply_noise(int16_t *samples, int count, double snr_db, uint64_t *rng)
{
    double power = 0.0;
    double scale;
    int i;
    if (snr_db <= -999.0) return;
    for (i = 0; i < count; ++i) power += (double)samples[i] * samples[i];
    if (power == 0.0) power = 1.0;
    scale = sqrt((power / count) / pow(10.0, snr_db / 10.0));
    for (i = 0; i < count; ++i) {
        double value = samples[i] + scale * rng_normal(rng);
        if (value > 32767.0) value = 32767.0;
        if (value < -32768.0) value = -32768.0;
        samples[i] = (int16_t)lrint(value);
    }
}

struct slip_queue {
    int16_t *samples;
    int count;
    int maximum;
};

/* Optional Gilbert-style frame-loss burst model.  CHAN_LOSS remains the
 * long-run fraction of erased frames and CHAN_BURST is the mean number of
 * consecutive erased frames.  Leaving CHAN_BURST unset (or setting it to 1)
 * deliberately retains the old independent-coin implementation, including
 * its PRNG draw sequence, so existing captures remain reproducible. */
struct loss_burst {
    int bad;
};

/* A continuous clock offset belongs in the sample stream, not in the FDM
 * carrier model.  This is a linear, sample-domain resampler: positive ppm
 * consumes the far stream slightly faster, negative ppm slightly slower.
 * `phase` is retained between 20 ms frames so the offset is smooth rather
 * than a periodic frame-sized discontinuity. */
struct smooth_drift {
    double phase;
    int16_t previous;
    int primed;
};

static void apply_smooth_drift(int16_t *samples, int count, double ppm,
                               struct smooth_drift *state)
{
    int16_t input[frame_samples];
    double ratio;
    double position;
    int i;
    if (ppm == 0.0 || count <= 0) return;
    if (count > frame_samples) return;
    ratio = 1.0 + ppm * 1e-6;
    if (ratio <= 0.0) return;
    memcpy(input, samples, (size_t)count * sizeof(*samples));
    position = state->phase;
    for (i = 0; i < count; ++i) {
        double x = position + i * ratio;
        int at = (int)floor(x);
        double fraction = x - at;
        int16_t left;
        int16_t right;
        double value;
        if (at < 0) left = state->primed ? state->previous : input[0];
        else left = input[at < count ? at : count - 1];
        ++at;
        if (at < 0) right = state->primed ? state->previous : input[0];
        else right = input[at < count ? at : count - 1];
        value = left + fraction * (right - left);
        if (value > 32767.0) value = 32767.0;
        if (value < -32768.0) value = -32768.0;
        samples[i] = (int16_t)lrint(value);
    }
    state->phase = position + count * ratio - count;
    while (state->phase >= 1.0) state->phase -= 1.0;
    while (state->phase <= -1.0) state->phase += 1.0;
    state->previous = input[count - 1];
    state->primed = 1;
}

static int apply_loss(int16_t *samples, int count, double loss, double burst,
                      uint64_t *rng, struct loss_burst *state)
{
    int erase = 0;
    if (loss <= 0.0) return 0;
    if (loss >= 1.0) {
        memset(samples, 0, (size_t)count * sizeof(*samples));
        return 1;
    }
    if (burst <= 1.0) {
        erase = rng_uniform(rng) < loss;
    } else {
        /* For a two-state chain, stationary P(bad)=p and mean bad-run B:
         * P(bad->good)=1/B, P(good->bad)=p/(B*(1-p)). */
        if (!state->bad && rng_uniform(rng) < loss / (burst * (1.0 - loss)))
            state->bad = 1;
        if (state->bad) {
            erase = 1;
            if (rng_uniform(rng) < 1.0 / burst) state->bad = 0;
        }
    }
    if (erase) memset(samples, 0, (size_t)count * sizeof(*samples));
    return erase;
}

static void apply_slip(int16_t *samples, int count, double events_per_second,
                       uint64_t *rng, struct slip_queue *queue, int *slips)
{
    int extra = 0;
    int i;
    if (events_per_second <= 0.0) return;
    memcpy(queue->samples + queue->count, samples, (size_t)count * sizeof(*samples));
    queue->count += count;
    if (rng_uniform(rng) < events_per_second * count / 8000.0) {
        extra = count / 2;
        memcpy(queue->samples + queue->count, queue->samples + queue->count - extra,
               (size_t)extra * sizeof(*samples));
        queue->count += extra;
        ++*slips;
        fprintf(stderr, "VBTSLIP count=%d\n", *slips);
        fflush(stderr);
    }
    if (queue->count > queue->maximum) {
        int discard = queue->count - queue->maximum;
        memmove(queue->samples, queue->samples + discard,
                (size_t)(queue->count - discard) * sizeof(*samples));
        queue->count -= discard;
    }
    for (i = 0; i < count; ++i)
        samples[i] = i < queue->count ? queue->samples[i] : 0;
    if (queue->count > count)
        memmove(queue->samples, queue->samples + count,
                (size_t)(queue->count - count) * sizeof(*samples));
    queue->count = queue->count > count ? queue->count - count : 0;
}

static int peer_socket(const char *role, int port)
{
    struct sockaddr_in address;
    int fd;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons((uint16_t)port);
    if (!strcmp(role, "server")) {
        int listener = socket(AF_INET, SOCK_STREAM, 0);
        int one = 1;
        if (listener < 0) return -1;
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
        if (bind(listener, (struct sockaddr *)&address, sizeof(address)) || listen(listener, 1)) return -1;
        fd = accept(listener, NULL, NULL); close(listener);
        if (fd >= 0) setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
        return fd;
    }
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    for (int i = 0; i < 200; ++i) {
        if (!connect(fd, (struct sockaddr *)&address, sizeof(address))) {
            int one = 1;
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
            return fd;
        }
        { struct timespec retry = { 0, 50000000L }; nanosleep(&retry, NULL); }
    }
    close(fd); return -1;
}

int main(int argc, char **argv)
{
    const char *name = getenv("VBT_PROFILE");
    const char *role = getenv("CHAN_ROLE");
    const struct vbt_profile *profile;
    struct vbt_path path;
    int audio_fd, peer, port;
    int timing = getenv("VBT_TIMING") && !strcmp(getenv("VBT_TIMING"), "1");
    int frame_count = 0;
    int loss_count = 0;
    int latency_count = 0;
    int delay_count = delay_samples();
    int delay_position = 0;
    const char *snr_text = getenv("CHAN_SNR");
    double snr_db = snr_text && *snr_text ? strtod(snr_text, NULL) : -1000.0;
    double loss = getenv("CHAN_LOSS") ? strtod(getenv("CHAN_LOSS"), NULL) : 0.0;
    double burst = getenv("CHAN_BURST") ? strtod(getenv("CHAN_BURST"), NULL) : 1.0;
    double tilt_db = getenv("CHAN_TILT") ? strtod(getenv("CHAN_TILT"), NULL) : 0.0;
    double slip = getenv("CHAN_SLIP") ? strtod(getenv("CHAN_SLIP"), NULL) : 0.0;
    double smooth_ppm = getenv("CHAN_SMOOTH_PPM") ? strtod(getenv("CHAN_SMOOTH_PPM"), NULL) : 0.0;
    double slip_max_ms = getenv("CHAN_SLIP_MAX_MS") ? strtod(getenv("CHAN_SLIP_MAX_MS"), NULL) : 500.0;
    uint64_t rng = getenv("CHAN_SEED") ? strtoull(getenv("CHAN_SEED"), NULL, 0) : 12345;
    struct loss_burst loss_state = { 0 };
    struct smooth_drift smooth_drift = { 0.0, 0, 0 };
    struct slip_queue slip_queue = { NULL, 0, (int)(8.0 * slip_max_ms) };
    int slips = 0;
    unsigned char frame[frame_bytes];
    unsigned char received[payload_bytes];
    int16_t *delay = delay_count ? calloc((size_t)delay_count, sizeof(*delay)) : NULL;
    double latency[500];
    struct timespec wrote_at;
    int have_wrote_at = 0;
    (void)argc;
    if (!name || !(profile = vbt_profile_find(name))) {
        fprintf(stderr, "vbt-chanshim: VBT_PROFILE must name a shared profile\n"); return 2;
    }
    if (delay_count && !delay) {
        fprintf(stderr, "vbt-chanshim: unable to allocate delay line\n"); return 2;
    }
    if (slip < 0.0) slip = 0.0;
    if (burst < 1.0) burst = 1.0;
    if (slip_max_ms < 20.0) slip_max_ms = 20.0;
    slip_queue.maximum = (int)(8.0 * slip_max_ms);
    if (slip > 0.0 &&
        !(slip_queue.samples = calloc((size_t)(slip_queue.maximum + frame_samples),
                                      sizeof(*slip_queue.samples)))) {
        fprintf(stderr, "vbt-chanshim: unable to allocate slip queue\n"); free(delay); return 2;
    }
    if (!role) role = "client";
    /* CHAN_SMOOTH_PPM names the client clock relative to the server clock.
     * The received stream therefore needs the opposite sign at the client. */
    if (!strcmp(role, "client")) smooth_ppm = -smooth_ppm;
    port = getenv("CHAN_PORT") ? atoi(getenv("CHAN_PORT")) : 45001;
    if (argc < 3 || (audio_fd = atoi(argv[argc - 2])) < 0 || (peer = peer_socket(role, port)) < 0) return 2;
    vbt_path_init_tilt(&path, profile, 8000, tilt_db);
    fprintf(stderr, "vbt-chanshim: role=%s profile=%s delay=%.0fms snr=%s loss=%.3f burst=%.2f smooth=%+.1fppm slip=%.2f/s tilt=%.1fdB\n", role,
            profile->name, delay_count / 8.0, snr_text && *snr_text ? snr_text : "off", loss, burst, smooth_ppm, slip, tilt_db);
    while (read_exact(audio_fd, frame, sizeof(frame)) > 0) {
        int32_t type;
        if (timing && have_wrote_at) {
            struct timespec now;
            clock_gettime(CLOCK_MONOTONIC, &now);
            latency[latency_count++] = elapsed_ms(&wrote_at, &now);
            if (latency_count == (int)(sizeof(latency) / sizeof(latency[0]))) {
                double sorted[500];
                int i;
                int over20 = 0;
                int over40 = 0;
                memcpy(sorted, latency, sizeof(sorted));
                qsort(sorted, latency_count, sizeof(sorted[0]), compare_double);
                for (i = 0; i < latency_count; ++i) {
                    if (latency[i] > 20.0) ++over20;
                    if (latency[i] > 40.0) ++over40;
                }
                fprintf(stderr,
                        "VBTLAT n=%d p50=%.2f p90=%.2f p99=%.2f max=%.2f ms over20=%.1f%% over40=%.1f%%\n",
                        latency_count, sorted[250], sorted[450], sorted[495], sorted[499],
                        100.0 * over20 / latency_count, 100.0 * over40 / latency_count);
                fflush(stderr);
                latency_count = 0;
            }
        }
        memcpy(&type, frame, sizeof(type));
        if (type != 0) continue;
        vbt_path_process(&path, (int16_t *)(frame + 4), frame_samples);
        apply_delay((int16_t *)(frame + 4), frame_samples, delay, delay_count,
                    &delay_position);
        apply_noise((int16_t *)(frame + 4), frame_samples, snr_db, &rng);
        loss_count += apply_loss((int16_t *)(frame + 4), frame_samples, loss,
                                 burst, &rng, &loss_state);
        if (write_exact(peer, frame + 4, payload_bytes) || read_exact(peer, received, payload_bytes) <= 0) break;
        apply_smooth_drift((int16_t *)received, frame_samples, smooth_ppm,
                           &smooth_drift);
        apply_slip((int16_t *)received, frame_samples, slip, &rng, &slip_queue, &slips);
        memset(frame, 0, sizeof(frame));
        memcpy(frame, &type, sizeof(type)); memcpy(frame + 4, received, payload_bytes);
        if (write_exact(audio_fd, frame, sizeof(frame))) break;
        if (timing) {
            clock_gettime(CLOCK_MONOTONIC, &wrote_at);
            have_wrote_at = 1;
        }
        ++frame_count;
        if (loss > 0.0 && frame_count % 500 == 0) {
            fprintf(stderr, "VBTLOSS frames=%d erased=%d burst=%.2f\n",
                    frame_count, loss_count, burst);
            fflush(stderr);
        }
    }
    fprintf(stderr, "vbt-chanshim: %d frames, %.1f s of audio, %d lost frames, %d slips\n",
            frame_count, frame_count * frame_samples / 8000.0, loss_count, slips);
    free(delay);
    free(slip_queue.samples);
    close(peer); return 0;
}
