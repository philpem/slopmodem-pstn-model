# Channel profile contract

Profiles will name a channel topology and reference a precise core revision.
They must declare the signal domain, sample rate, level plan, directional
random-stream policy, and every enabled impairment.  A bare SNR is not a PSTN
profile.

The first usable profiles are implemented by `vbt_profile`:

- `eu-clean`: ETSI LL-2 at both endpoints and one exact A-law pass;
- `eu-long`: ETSI LL-1 followed by ETSI LL-2 and one exact A-law pass;
- `eu-stress-both-long`: ETSI LL-1 at both endpoints and one exact A-law pass.

They deliberately model only the V.56bis loop attenuation data and G.711 that
the current C library implements. They do not imply a particular NTP level,
G.712 group-delay realisation, return loss, hybrid, or analogue noise floor.
Those become separately declared primitives rather than undocumented defaults.

Measured, endpoint-specific curves are documented under `measurements/` and
will only become selectable profiles once their direction and peer applicability
are complete.
