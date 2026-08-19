# Slopmodem PSTN Model

Portable channel primitives and test assets for comparing voiceband modems over
identical, reproducible channels.

The model's requirements, standards references, profile taxonomy, and level
calibration live in [the PSTN voiceband channel model](docs/pstn_voiceband_channel_model.md).
That document is the design contract; code and tests must identify which of its
profiles they implement rather than treating an arbitrary SNR as a line model.

This repository supplies only common sample-domain modelling and test
components. Modem implementations, endpoint control, credentials, captures,
and transport adapters belong in the consuming projects.

## Initial scope

The first exported primitive is exact G.711 A-law and mu-law companding,
including controlled tandem/law-conversion processing. It establishes the
project's basic contract:

- C99, no third-party runtime dependency;
- signed 16-bit PCM buffers and an explicit sample rate at the caller boundary;
- deterministic, measured self-tests;
- no environment variables or transport ownership in the core API.

The initial `eu-clean`, `eu-long`, and `eu-stress-both-long` profiles apply the
V.56bis ETSI LL-2/LL-1 attenuation data and an exact A-law pass. They are an
attenuation-and-codec baseline, not a claim to model every real line-card
filter, impedance transformation, echo path, or analogue noise source.

The next planned primitives are calibrated noise, bounded codec-filter/group-
delay realisations, and impedance/hybrid echo. They will be imported only with
independent tests and an explicit legacy-compatibility profile;
environment-variable vocabulary is not the core API.

`vbt-chanshim` also exposes a deliberately test-only packet-erasure control.
`CHAN_LOSS` is the long-run erased 20 ms-frame fraction.  With its default
`CHAN_BURST=1`, it retains the historical independent-frame loss behavior.
For `CHAN_BURST>1`, loss follows a deterministic two-state process with that
mean consecutive-erasure length while preserving `CHAN_LOSS` as the stationary
erasure fraction.  This distinguishes stationary noise/rate stress from the
bursty RTP-loss failures which can cause a modem retrain; it is not a jitter
buffer or PLC model.

`CHAN_SMOOTH_PPM` is an independent, opt-in test shim control for relative
sample-clock offset.  It linearly resamples the received stream with continuous
phase across frames; positive values name the client clock relative to the
server, and the two directions receive opposite offsets.  It is a smooth
clock-recovery model, not the harsher whole-sample jitter-buffer slips exposed
by `CHAN_SLIP`, and is intentionally off by default.

## Build and test

```sh
make check
```

## Licence

The code and documentation in this repository are licensed under the
[MIT License](LICENSE). Third-party material used alongside this toolkit
remains subject to its own terms.
