# Slopmodem PSTN Model

Portable, vendor-neutral channel primitives and test assets for comparing
voiceband modems over identical, reproducible channels.

The model's requirements, standards references, profile taxonomy, and level
calibration live in [the PSTN voiceband channel model](docs/pstn_voiceband_channel_model.md).
That document is the design contract; code and tests must identify which of its
profiles they implement rather than treating an arbitrary SNR as a line model.

This repository intentionally does **not** contain modem DSP, vendor drivers,
SIP credentials, captures, PTY control, or a particular modem's launch
protocol. Those belong in the consuming projects. It supplies the common
sample-domain pieces which otherwise make a SmartLink-versus-Conexant result
depend on two subtly different channel implementations.

## Initial scope

The first exported primitive is exact G.711 A-law and mu-law companding,
including controlled tandem/law-conversion processing. It establishes the
project's basic contract:

- C99, no third-party runtime dependency;
- signed 16-bit PCM buffers and an explicit sample rate at the caller boundary;
- deterministic, measured self-tests;
- no environment variables or transport ownership in the core API.

The next planned primitives are deterministic impairment, smooth clock drift,
and bidirectional echo. They will be imported only with independent tests and
an explicit compatibility profile for the existing SmartLink `chanshim.py`
model; the legacy `CHAN_*` vocabulary is not the core API.

## Build and test

```sh
make check
```

## Licence

The code and documentation in this repository are licensed under the
[MIT License](LICENSE). It deliberately excludes modem DSP, vendor drivers,
and any third-party captures or standards documents that a consuming project
may use alongside this toolkit.
