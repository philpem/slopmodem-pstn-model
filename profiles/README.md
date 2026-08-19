# Channel profile contract

Profiles will name a channel topology and reference a precise core revision.
They must declare the signal domain, sample rate, level plan, directional
random-stream policy, and every enabled impairment.  A bare SNR is not a PSTN
profile.

The initial planned profiles are `compat-chanshim-v1`, `pstn-eu-clean`, and
`voip-g711-vbd-good`.  They are intentionally not published as usable profiles
until the corresponding primitives and reference-response tests exist.
