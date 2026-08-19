# Voiceband PSTN Channel Model: Europe, North America, International Interworking and VoIP

**Scope:** software simulation of a 2-wire analogue voiceband PSTN connection, primarily from the digital-switch/digital-trunk era onward (roughly the System X / digital local exchange / Bellcore LSSGR period), with analogue impairments concentrated in the subscriber access loops and analogue line interfaces.

**Primary use case:** modem and other voice-band-data testing rather than subjective speech-quality simulation.

**Status of numerical values:** unless explicitly described as measured or representative, figures below are requirements, limits, design objectives, test-model values, or maintenance thresholds from the cited standards. They should not be interpreted as saying that every real line sat exactly at the limit.

---

## 1. Executive summary

A mature digital PSTN should **not** be modelled as a long analogue circuit with distance-dependent hiss, carrier-frequency error and arbitrary phase distortion. A more representative model is:

```text
terminal A
   |
analogue NTP / subscriber loop A
   |
2-wire line card + hybrid + voiceband filters
   |
G.711 PCM (A-law in most of Europe, mu-law in North America)
   |
digital switching / digital trunk network
   |
G.711 PCM decode
   |
2-wire line card + hybrid + voiceband filters
   |
subscriber loop B / analogue NTP
   |
terminal B
```

For an ordinary national call over an all-digital core, the main impairments are therefore:

- frequency-dependent copper loss and impedance;
- exchange line-card anti-alias/reconstruction filtering;
- bounded group-delay distortion from those filters;
- G.711 companding and quantisation;
- analogue line-card and induced loop noise;
- longitudinal-to-metallic conversion of mains interference;
- cable and exchange crosstalk;
- hybrid mismatch and echo;
- occasional impulses or spurious tones;
- fixed network delay.

Several impairments familiar from older analogue long-haul telephone models should normally be **absent** from an all-digital trunk profile: analogue-carrier frequency offset, FDM-derived phase jitter/phase roll, and long-haul analogue attenuation/delay distortion. ITU-T V.56bis explicitly associates frequency offset and carrier phase effects with analogue SSB/FDM facilities and treats them as absent in its PCM-only cases [V56bis].

North American profiles additionally deserve explicit models for **loaded loops, bridge taps and DS1 robbed-bit signalling (RBS)**. International Europe↔North-America profiles add **A-law/mu-law conversion, extra PCM/ADPCM tandems where historically applicable, and larger echo/delay cases**.

Modern SIP/VoIP access changes the problem again: SIP is signalling; the audio normally travels as RTP. Packetisation delay, jitter, packet loss, jitter-buffer behaviour, packet-loss concealment and transcoding become important. These impairments are qualitatively different from analogue noise.

Most importantly for implementation, **do not define the realistic channel by an arbitrary relative SNR**. Define physical/reference levels and absolute noise levels first; calculate SNR/TNR afterwards.

---

# 2. Level calibration: the coordinate system the simulator needs

## 2.1 dBm, dBr and dBm0

ITU-T G.100 defines `dBm0` in terms of a transmission-reference point. At the reference frequency (nominally 1020 Hz), if a point has relative level `x dBr`, then a signal of `L dBm0` has an actual power level of:

\[
L_{dBm}=L_{dBm0}+x_{dBr}
\]

and therefore:

\[
L_{dBm0}=L_{dBm}-x_{dBr}
\]

[G100].

For a resistive termination `R`, conversion between absolute dBm and RMS voltage is:

\[
V_{RMS}=\sqrt{10^{(L_{dBm}-30)/10}R}
\]

For a nominal complex voiceband impedance, G.100 defines the voltage using the magnitude of the nominal impedance at 1020 Hz [G100].

Useful resistive examples:

| Level | 600 ohm | 900 ohm |
|---:|---:|---:|
| 0 dBm | 0.7746 Vrms | 0.9487 Vrms |
| -9 dBm | 0.2748 Vrms | 0.3366 Vrms |
| -13 dBm | 0.1734 Vrms | 0.2124 Vrms |

These are **absolute analogue powers**, not dBm0 until a relative-level point has been specified.

## 2.2 European NTP relative levels

ETSI EG 201 188 is unusually useful because it defines the level plan at the presented analogue Network Termination Point (NTP), rather than only at an internal exchange test point. It establishes a fictitious **A-law digital 0 dBr point** and recommends, at 1020 Hz [ETSI201188]:

| Direction at NTP | Relative level |
|---|---:|
| subscriber/NTP → network | **Li = +4 ± 2 dBr** |
| network → subscriber/NTP | **Lo = -11 ± 2 dBr** |

Thus a physical signal measured at the NTP and sent toward the network can be converted to dBm0 using `dBm0 = dBm - Li`; received signals use `dBm0 = dBm - Lo`.

This asymmetry is intentional. It provides useful transmission loss and stability/echo margin around the 2-wire/4-wire conversion.

ETSI uses the harmonised reference impedance:

\[
Z_{ref}=270\ \Omega +(750\ \Omega \parallel 150\ \mathrm{nF})
\]

At 1020 Hz its magnitude is approximately 842 ohms. Consequently a nominal 0 dBm0 received tone at an NTP with `Lo = -11 dBr` is physically -11 dBm there (about 0.259 Vrms using the G.100 apparent-power convention and `|Z|≈842 ohm`). This is only a calibration example; ordinary modem carriers are usually well below 0 dBm0.

ETSI also requires the NTP to tolerate at least 1.8 Vrms sinusoidal input without significant clipping and relates this to the +3.14 dBm0 A-law overload point [ETSI201188].

## 2.3 Modem/data levels

ITU-T V.2 gives network-planning guidance for data on telephone circuits. For continuously transmitted data tones, it uses **-13 dBm0 at the input to an international circuit** as the planning maximum/nominal target; subscriber equipment must not exceed 1 mW at any frequency [V2].

V.56bis defines a particularly useful modem-channel calibration: for its TNR measurement, the modem-side 1 kHz tone is **-9 dBm at the modem line terminals**, and the level at the simulator test point is reduced by the 1 kHz loss of the local loop. Noise for TNR is measured through a **3 kHz flat** weighting filter [V56bis].

These facts make it possible to give a software sample an actual level. They also show why a bare `SNR = 18 dB` is not comparable with standards noise figures until signal level, reference point and measurement bandwidth/weighting are known.

## 2.4 G.711 digital calibration

G.711 defines the relationship between the PCM code space and dBm0. A 1 kHz reference sequence represents 0 dBm0, and the theoretical sine-wave load capacities are [G711]:

- A-law: **+3.14 dBm0**;
- mu-law: **+3.17 dBm0**.

For a simulator, the safest calibration is to implement exact G.711 code tables and verify the digital↔analogue scale against the G.711 reference sequences, rather than assuming that floating-point `1.0` has an arbitrary telecom meaning.

## 2.5 Why `CHAN_SNR=18` should remain stress-only

A relative per-frame AWGN control such as:

```text
noise_rms = frame_signal_rms / 10^(CHAN_SNR/20)
```

has two properties unlike a normal PSTN noise floor:

1. the noise level follows the instantaneous programme/modem level;
2. the noise collapses during silence and rises when the signal becomes louder.

It is therefore a useful **stress/fuzzing control**, but not a standards-calibrated PSTN impairment.

Recommended split:

```yaml
noise:
  # Standards/reality-oriented mode
  absolute:
    level: -68
    unit: dBm                # or dBm0p / dBrnC0 as appropriate
    reference_point: eo_test_point
    weighting: flat_3k

  # Optional artificial stress mode
  relative_awgn:
    enabled: false
    snr_db: 18
```

The realistic path should synthesize a signal-independent noise process, pass it through the appropriate measurement weighting, and scale it to the required **absolute** level. SNR/TNR is then an output measurement:

\[
SNR=P_{signal}-P_{noise}
\]

provided both powers are measured at the **same point with the same bandwidth/weighting**.

Do not directly compare:

- V.56bis `-68 dBm` added-noise cases;
- G.712 `dBm0p` psophometrically weighted limits;
- North American `dBrnC0` C-message-weighted limits;
- a frame-relative AWGN SNR.

They describe different reference systems or measurement filters.

---

# 3. Common digital-PSTN channel primitives

## 3.1 Subscriber copper

A subscriber pair is a distributed transmission line with frequency-dependent series resistance/inductance and shunt capacitance/conductance. For a physical model:

\[
\gamma(f)=\sqrt{(R+j\omega L)(G+j\omega C)}
\]

and the line should be terminated by the actual/reference source and load impedances rather than treated as a simple scalar attenuator.

This gives, in one primitive, frequency-dependent loss, phase, impedance transformation and bridge-tap behaviour.

## 3.2 Exchange codec/line-card filters

Do not represent the exchange merely as a generic 300–3400 Hz Butterworth filter. G.712 provides attenuation masks and **design-objective** group-delay masks for PCM channels [G712]. For a 2-wire analogue↔digital channel, absolute group-delay design objectives include:

| Direction | Absolute group delay objective |
|---|---:|
| 2-wire analogue → digital | < 450 us |
| digital → 2-wire analogue | < 300 us |
| 2-wire analogue → 2-wire analogue | < 750 us |

G.712 Figure 9 gives a 2-wire analogue↔digital group-delay-distortion mask with approximately:

| Frequency region | Maximum distortion |
|---|---:|
| 500–600 Hz | 0.90 ms |
| 600–1000 Hz | 0.45 ms |
| 1000–2600 Hz | 0.15 ms |
| 2600–2800 Hz | 0.75 ms |

**These are explicitly stated by G.712 to be design objectives.** They are appropriate as bounded worst/profile inputs, not as a claim that every exchange line card sits on the mask [G712].

Q.552 should still be used for the complete 2-wire analogue exchange-interface context, including level plan, balance, echo/stability, analogue noise sources and related interface performance [Q552].

## 3.3 G.711 quantisation

Implement A-law and mu-law exactly. Do **not** add a second Gaussian source labelled “G.711 quantisation noise”; the quantisation error is signal-dependent and is already present when the real compander is used.

G.712 also cautions that because of quantisation it is not necessarily valid to add the specified noise powers as if all components were independent analogue Gaussian sources [G712].

## 3.4 Idle noise

G.712 weighted idle-noise limits include [G712]:

| Channel | Weighted idle-noise limit |
|---|---:|
| 2-wire analogue → digital | < -67 dBm0p |
| digital → 2-wire analogue | < -70 dBm0p |
| 2-wire analogue → 2-wire analogue | < -65 dBm0p |

These are limits, not typical measured floors.

V.56bis's cleaner PCM network combinations instead use an explicit **-68 dBm added-noise** source and distinguish that from more severe TNR-driven analogue cases [V56bis]. Again, preserve V.56bis's own test-point definition and 3-kHz-flat measurement convention rather than relabelling -68 dBm as -68 dBm0p.

## 3.5 Mains pickup and longitudinal balance

Mains interference should normally be modelled as a **longitudinal** voltage that is converted into differential/metallic audio by imperfect pair and interface balance, rather than as an invariant 50/60 Hz tone on every call.

A useful model is:

\[
V_{metallic}(f)=V_{longitudinal}(f)10^{-LCL(f)/20}
\]

with harmonics and site-dependent longitudinal field strength.

## 3.6 Crosstalk

Separate at least:

- central-office/interface crosstalk, which has tight equipment limits;
- outside-plant binder crosstalk, which is cable/topology/occupancy dependent.

For voiceband modelling, crosstalk is better represented as one or more actual interfering voiceband signals passed through coupling filters than as generic white noise.

## 3.7 Hybrid mismatch and echo

A serious modem model should be bidirectional. The 2-wire/4-wire hybrid creates a leakage path whose magnitude and phase depend on the mismatch between the balancing network and the actual subscriber-loop impedance.

A simplistic delayed copy can be useful for stress testing, but a better model computes a frequency-dependent echo path from the line and balance impedances.

V.56bis parameterises echo using **transhybrid loss (THL)** and **round-trip delay (RTD)**, with test combinations typically using THL values in the 12–22 dB range [V56bis].

---

# 4. European / ETSI digital-PSTN profile

## 4.1 Representative architecture

For a System-X-era or equivalent European call:

```text
European analogue NTP
 -> local copper pair
 -> 2-wire exchange line interface
 -> A-law G.711 @ 8 ksample/s
 -> digital TDM switching/trunking
 -> A-law G.711 decoder
 -> 2-wire exchange line interface
 -> local copper pair
 -> European analogue NTP
```

The trunk should normally be bit/digitally transparent at the voice-channel level. Fixed digital delay can be added, but classic analogue carrier impairments should not be added merely because the call is geographically long.

## 4.2 ETSI NTP impedance and return loss

ETSI EG 201 188 uses:

\[
270\ \Omega +(750\ \Omega \parallel 150\ \mathrm{nF})
\]

and recommends minimum NTP return loss [ETSI201188]:

| Frequency | Minimum return loss |
|---|---:|
| 200–300 Hz | 8 dB |
| 300–500 Hz | 8→10 dB |
| 500–1250 Hz | 10→14 dB |
| 1250–3400 Hz | 14 dB |
| 3400–3800 Hz | 14→12 dB |

For loops above about 750 ohm DC resistance the lower-frequency values may not always be achievable.

## 4.3 Longitudinal balance

ETSI EG 201 188 gives NTP longitudinal-conversion-loss design targets [ETSI201188]:

| Frequency | LCL target |
|---|---:|
| 50 Hz | >= 40 dB |
| 200–600 Hz | >= 40 dB |
| 600–3800 Hz | >= 46 dB |

The document explicitly describes these as a design target for the equipment delivering the NTP and for sufficiently balanced cable pairs.

## 4.4 V.56bis ETSI local-loop models

V.56bis contains two highly useful ETSI local-loop test models [V56bis].

### ETSI LL-2: short/medium unloaded loop

- approximately 1.5 km of 0.5 mm cable;
- nominal DC resistance approximately 252 ohm;
- 1 kHz reference loss **1.8 dB**.

Selected attenuation distortion relative to the 1-kHz reference:

| Frequency | Relative AD | Approx. total loop loss |
|---:|---:|---:|
| 300 Hz | -0.09 dB | 1.71 dB |
| 600 Hz | -0.07 dB | 1.73 dB |
| 1000 Hz | reference | 1.80 dB |
| 1600 Hz | +0.15 dB | 1.95 dB |
| 2400 Hz | +0.44 dB | 2.24 dB |
| 3000 Hz | +0.72 dB | 2.52 dB |
| 3400 Hz | +0.92 dB | 2.72 dB |
| 4000 Hz | +1.26 dB | 3.06 dB |

Its copper envelope-delay variation is small: about +8 us at 300 Hz and -9.6 us at 3400 Hz relative to the V.56bis delay reference [V56bis, Table A.2].

### ETSI LL-1: longer unloaded loop

- approximately 4 km of 0.5 mm cable;
- nominal DC resistance approximately 672 ohm;
- 1 kHz reference loss **4.7 dB**.

Selected values:

| Frequency | Relative AD | Approx. total loop loss |
|---:|---:|---:|
| 300 Hz | -0.74 dB | 3.96 dB |
| 600 Hz | -0.51 dB | 4.19 dB |
| 1000 Hz | reference | 4.70 dB |
| 1600 Hz | +1.04 dB | 5.74 dB |
| 2400 Hz | +2.64 dB | 7.34 dB |
| 3000 Hz | +3.85 dB | 8.55 dB |
| 3400 Hz | +4.62 dB | 9.32 dB |
| 4000 Hz | +5.74 dB | 10.44 dB |

The key modelling result is that a normal **unloaded** copper loop mainly creates attenuation tilt and impedance change. Its group-delay variation is only tens of microseconds. Much larger voiceband group-delay distortion can come from codec/filter limits.

## 4.5 Physical PE05 cable model

ETSI TS 101 388 provides cable models suitable for computing arbitrary loop lengths. A useful approximate voiceband PE05 parameter set is around:

- `R ≈ 179 ohm/km`;
- `L ≈ 0.674 mH/km`;
- `C ≈ 50 nF/km`;
- very small shunt conductance in the voiceband model.

[ETSI101388].

This is preferable to interpolating canned curves when arbitrary loop lengths, terminations and bridge/tap networks are desired.

## 4.6 Recommended European presets

```yaml
EU_clean:
  loop_A: ETSI_LL2
  loop_B: ETSI_LL2
  codec: G711_A
  network: digital_pcm
  network_added_noise: V56bis_clean
  legacy_fdm: false

EU_long:
  loop_A: ETSI_LL1
  loop_B: ETSI_LL2
  codec: G711_A
  network: digital_pcm

EU_stress_both_long:
  loop_A: ETSI_LL1
  loop_B: ETSI_LL1
  codec: G711_A
  network: digital_pcm
```

These are engineering presets, not probability claims about a particular operator.

---

# 5. North American / Bell System / Bellcore-era profile

## 5.1 Standards context

Bellcore's **TR-NWT-000507, LSSGR: Transmission, Section 7, Issue 5 (December 1993)** contained requirements and objectives for local-switch transmission performance. The document is commercial, but Telcordia/Ericsson's catalogue confirms its scope and its replacement by GR-507 [TELCORDIA507].

Public U.S. Rural Utilities Service (RUS) digital-switch requirements from the same engineering era explicitly reference Bellcore network material and provide useful public numerical requirements for digital stored-program-controlled exchanges [RUS1755]. FCC Part 68 is also useful, but mainly as a **terminal-equipment/network-protection specification**, not as a specification of normal network noise/distortion [FCC68].

V.56bis is especially valuable because its EIA loop models and many of its network combinations were based on North American modem/network modelling work [V56bis].

## 5.2 Representative architecture

```text
US analogue line / network interface
 -> subscriber loop (possibly mixed gauge, bridge taps, loading coils)
 -> CO line card or digital loop carrier remote terminal
 -> G.711 mu-law @ 8 ksample/s
 -> DS0 / DS1 / digital switching
 -> optional robbed-bit signalling effects
 -> G.711 mu-law decode
 -> subscriber loop
 -> analogue line
```

## 5.3 EIA local-loop profiles

Useful V.56bis EIA test loops include [V56bis]:

| Loop | Broad construction | DC R | 1-kHz loss | ~3.4-kHz loss | Use |
|---|---|---:|---:|---:|---|
| EIA LL-1 | short 0.41-mm loop | 167 ohm | 1.2 dB | ~1.4 dB | very clean/short |
| EIA LL-2 | mixed 0.41/0.51-mm | 491 ohm | 3.2 dB | 5.1 dB | strong baseline |
| EIA LL-3 | unloaded + bridge tap | 585 ohm | 3.8 dB | ~6.4 dB | bridge-tap case |
| EIA LL-4 | long 0.41-mm | 1002 ohm | 6.1 dB | 10.8 dB | long unloaded |
| EIA LL-5 | mixed + bridge tap | 1066 ohm | 7.0 dB | ~13.4 dB | severe unloaded/tap |
| EIA LL-6 | mixed, four 88-mH coils | 1300 ohm | 6.6 dB | 19.7 dB | loaded-loop stress |
| EIA LL-7 | mixed, five 88-mH coils | 1300 ohm | 5.9 dB | ~16.6 dB | alternate loaded |

### EIA LL-2 baseline

V.56bis Table A.3 gives 3.2 dB reference loss at 1 kHz. Relative attenuation reaches +1.0 dB at 2.4 kHz, +1.5 dB at 3 kHz and +1.9 dB at 3.4 kHz. Delay variation remains small: about +7.7 us at 300 Hz and -7.1 us at 3.4 kHz relative to the V.56bis delay reference [V56bis].

This makes LL-2 a good default "ordinary North American loop" test profile.

## 5.4 Loading coils

Loaded loops are qualitatively different. V.56bis EIA LL-6 includes four **88 mH** loading coils. The loop has only 6.6 dB reference loss at 1 kHz, but the loading network produces a sharp high-frequency cutoff [V56bis, Table A.8]:

| Frequency | Relative AD | Approx. total loss |
|---:|---:|---:|
| 2400 Hz | +1.3 dB | 7.9 dB |
| 2800 Hz | +3.4 dB | 10.0 dB |
| 3000 Hz | +4.9 dB | 11.5 dB |
| 3200 Hz | +5.2 dB | 11.8 dB |
| 3300 Hz | +8.0 dB | 14.6 dB |
| 3400 Hz | +13.1 dB | 19.7 dB |
| 3500 Hz | +18.2 dB | 24.8 dB |
| 4000 Hz | +36.8 dB | 43.4 dB |

Its delay distortion rises dramatically around the cutoff, reaching about **759 us at 3.2 kHz and 680 us at 3.3 kHz** in the V.56bis table.

Do not smear this behaviour into every U.S. line. Implement loaded loops as a distinct topology/profile.

## 5.5 Bridge taps

EIA LL-3 and LL-5 contain unterminated bridge-tapped sections. The best software representation is an **open-ended transmission-line stub**, not generic attenuation. This naturally produces frequency-dependent impedance and reflections.

Bridge taps are less catastrophic in the narrow voiceband than in xDSL, but are still relevant to modem equalisation and echo/hybrid balance.

## 5.6 North American switch/network limits

The public RUS digital-switch requirements give useful Bellcore-era style limits [RUS1755]. Examples include:

- nominal 2-wire voice-frequency port impedance: **900 ohm**;
- line-to-line insertion loss at 1004 Hz: **0–2 dB**;
- line-to-line frequency response relative to 1004 Hz:
  - at 60 Hz: at least 20 dB attenuation;
  - at 300 Hz: -1 to +3 dB;
  - 600–2400 Hz: ±1 dB;
  - at 3200 Hz: -1 to +3 dB;
- overload: approximately **+3 dBm0**;
- central-office crosstalk isolation: at least about **75 dB** across the voiceband;
- absolute analogue-to-analogue switch delay: up to about **1 ms at 1800 Hz**;
- EDD bounds: approximately 190 us (1–2.6 kHz), 350 us (0.8–2.8 kHz), 500 us (0.6–3 kHz), 700 us (0.4–3.2 kHz).

These are equipment/network requirements, not a claim about typical values.

## 5.7 North American noise

The RUS digital-switch requirements specify terminated-call steady idle noise no worse than about **23 dBrnC0 maximum**, with **18 dBrnC0 or less average**, C-message weighted [RUS1755]. Using the conventional dBrn reference of -90 dBm, these correspond numerically to about -67 and -72 dBm0 respectively, but retain the **C-message weighting** in the simulator rather than treating them as unweighted noise.

A Bell System Practice gives an especially useful outside-plant maintenance perspective. BSP 331-850-505 (1975) deliberately measures subscriber-loop noise so that central-office battery noise is excluded, and sets the following action thresholds [BSP331850505]:

| Metallic loop noise | Maintenance action |
|---:|---|
| <=10 dBrnC | OK / no further action |
| 11–20 dBrnC | check for possible trouble |
| >20 dBrnC | station measurement / immediate review |

This is a valuable reminder that a “normal loop” should not be configured at the fault threshold merely because the threshold is documented.

The RUS switch requirement also limits impulse noise to no more than five events exceeding 54 dBrnC0 in a five-minute test interval [RUS1755]. Implement these as rare transient events, not by increasing the continuous AWGN level.

## 5.8 60-Hz induction and balance

North American line interfaces use 60-Hz power environments. The RUS digital-switch requirements give longitudinal balance values around [RUS1755]:

| Frequency | Minimum balance |
|---|---:|
| 60–2000 Hz | 60 dB |
| 2700 Hz | 55 dB |
| 3400 Hz | 50 dB |

Again, model 60/120/180-Hz interference as a longitudinal source converted by imperfect balance, with a separate poor-balance/fault profile.

## 5.9 Robbed-bit signalling

V.56bis defines DS1 robbed-bit signalling as use of the least-significant PCM bit in every 6th and 12th frame. On affected samples the signal is effectively quantised to seven bits, producing a low-level impulse-like error [V56bis].

This should be simulated in the **mu-law codeword domain**, not as Gaussian noise:

```text
PCM sample
 -> mu-law encode
 -> on robbed frames force/replace signalling bit
 -> mu-law decode
```

RBS should be optional. It was historically important but declined as common-channel signalling became prevalent [V56bis].

## 5.10 FCC Part 68: use carefully

Historical FCC Part 68 primarily protects the public network from attached terminal equipment. It defines terminal-interface limits, test terminations, signal-power restrictions and transverse balance. For example, the 1999 rules specify at least 40 dB off-hook transverse balance from 200–4000 Hz for registered analogue voiceband equipment [FCC68].

Use Part 68 to model **what the modem/telephone may present to the line**, not as the source of a normal network noise floor.

## 5.11 Recommended U.S. presets

```yaml
US_clean:
  loop_A: EIA_LL1
  loop_B: EIA_LL2
  codec: G711_MU
  robbed_bit: false

US_normal:
  loop_A: EIA_LL2
  loop_B: EIA_LL2
  codec: G711_MU
  robbed_bit: optional

US_long:
  loop_A: EIA_LL4
  loop_B: EIA_LL2
  codec: G711_MU

US_bridge_tap:
  loop_A: EIA_LL3
  loop_B: EIA_LL2
  codec: G711_MU

US_loaded:
  loop_A: EIA_LL6
  loop_B: EIA_LL2
  codec: G711_MU

US_loaded_both_stress:
  loop_A: EIA_LL7
  loop_B: EIA_LL7
  codec: G711_MU
```

---

# 6. Europe ↔ North America / transatlantic calls

A cross-domain call is not just “European loop + American loop”. The international/digital interworking layer adds several specific possibilities.

## 6.1 A-law ↔ mu-law conversion

G.711 and G.802 specify that when countries using different PCM laws interwork, the **international digital link carries A-law**, and the necessary A-law/mu-law conversion is performed by the mu-law country [G711] [G802].

Therefore a representative Europe→U.S. digital path is:

```text
EU NTP
 -> EU loop/line card
 -> A-law PCM
 -> international A-law digital link
 -> A-law <-> mu-law digital conversion in the mu-law domain/country
 -> U.S. digital network
 -> mu-law line card
 -> U.S. loop/NTP
```

The conversion is a **digital code conversion**, not automatically an analogue D/A→A/D tandem. Do not insert another analogue filter/noise stage merely because the companding law changes.

If a historical network actually contains an analogue tandem or another PCM encode/decode pair, model that separately.

## 6.2 PCM tandems

V.56bis defines a tandem connection as a path in which a digital signal has been converted back to voiceband analogue and then re-encoded, or an equivalent extra conversion chain, and notes that it significantly increases signal-to-total-distortion impairment [V56bis].

Its intercontinental profiles contain **one to three tandem links** in different cases [V56bis].

For software:

```text
# law conversion only
A-law code -> table conversion -> mu-law code

# actual PCM tandem
PCM decode -> analogue/filter domain -> PCM encode
```

Keep these distinct.

## 6.3 ADPCM compression

V.56bis's intercontinental test combinations deliberately include 32-kbit/s and 40-kbit/s ADPCM links, including G.726 cases. It states that the Table 1b combinations are intended to cover typical intercontinental connections containing an ADPCM link, while PCM-only intercontinental connections are adequately represented by the PCM intracontinental cases [V56bis].

This is historically important for modem simulation because ADPCM creates signal-dependent distortion unlike simple band-limited AWGN.

Recommended optional blocks:

```yaml
international_codec:
  none: true            # clean 64 kbit/s PCM
  g726_32k: false
  g726_40k: false
```

## 6.4 Robbed-bit signalling across domains

The international A-law link itself should not be treated as a robbed-bit DS1 channel merely because one endpoint is American. However, an American domestic DS1 segment may have introduced RBS **before or after** the international gateway. Once a PCM sample has been altered by RBS, the resulting waveform error can survive subsequent A/mu conversion.

Therefore place RBS on the applicable U.S. domestic DS1 segment, not globally on the transatlantic bearer.

## 6.5 Echo and long delay

Long international delay makes hybrid echo much more intrusive. V.56bis therefore explicitly includes echo with RTD and THL rather than pretending that international degradation is one generic AWGN value.

Representative V.56bis values include [V56bis]:

| Class | RTD examples | THL examples |
|---|---|---|
| intracontinental digital | 35 ms, 80 ms | 12–22 dB |
| intercontinental terrestrial/mixed | 100, 150, 200 ms | 12–22 dB |
| satellite-associated | 700 ms | 12–22 dB |
| exceptional/double-satellite model | 1180 ms | 12–20 dB |

V.56bis even gives a transatlantic connection representation with 40-kbit/s ADPCM, analogue switching/PCM tandems and a **double satellite hop** for its 1180-ms case [V56bis].

These should be separate channel profiles, not random delay values on every international call.

## 6.6 Geostationary satellite versus terrestrial/fibre

Do not equate a modern transatlantic IP RTT of 130–150 ms with a geostationary satellite telephone circuit.

A 130–150 ms IP RTT corresponds, if roughly symmetric, to about **65–75 ms network delay one way before endpoint packetisation/jitter-buffer/codec delay**.

By contrast, ITU-T G.114 treats satellite hops as a special high-delay case and V.56bis uses around **700 ms RTD** for several intercontinental satellite-associated modem test combinations [G114] [V56bis]. The problem is qualitatively similar — delay makes echo control and interactive conversation harder — but the magnitude is very different.

## 6.7 Legacy analogue/FDM international segments

For a mostly-digital 1990s transatlantic profile, do **not** add classic FDM impairments by default. V.56bis reserves phase jitter and frequency offset for its more severe/legacy combinations and explains that such effects originate in analogue carrier facilities [V56bis].

If a legacy analogue-carrier profile is desired, V.56bis provides bounded cases including:

- attenuation-distortion curves `AD-*`;
- envelope-delay-distortion curves `EDD-*`;
- approximately 3-degree peak-to-peak 50-Hz phase jitter in selected severe combinations;
- small frequency offsets, for example fractions of a hertz;
- TNR values around 30–39 dB in those severe analogue-style cases.

These belong in an explicit **legacy-FDM stress profile**, not the standard digital transatlantic path.

## 6.8 Suggested transatlantic presets

```yaml
EU_US_clean_pcm:
  access_A: EU_normal
  gateway_A_to_MU: true
  international_codec: pcm64_alaw
  pcm_tandems: 0
  adpcm: none
  rbs_us_domestic: false
  rt_delay_ms: 130       # example profile, not universal
  echo_model: normal

EU_US_1990s_mixed:
  access_A: EU_normal
  access_B: US_normal
  gateway_A_to_MU: true
  pcm_tandems: 1
  adpcm: g726_32k
  rbs_us_domestic: optional
  rt_delay_ms: 200
  echo_model: V56bis_16_20dB

EU_US_satellite:
  access_A: EU_normal
  access_B: US_normal
  gateway_A_to_MU: true
  adpcm: historical_optional
  rt_delay_ms: 700
  echo_model: V56bis_satellite

EU_US_double_satellite_stress:
  rt_delay_ms: 1180
  adpcm: g726_40k
  pcm_tandems: 2_or_more
  echo_model: severe
```

The YAML is a proposed simulator vocabulary, not language copied from a standard.

---

# 7. SIP / RTP / VoIP access

## 7.1 SIP is signalling; RTP is the media path

SIP establishes/modifies/terminates sessions [RFC3261]. The voice samples normally travel in RTP [RFC3550]. Therefore the channel model should treat “SIP delay” and **media-path delay** separately.

For a POTS-to-POTS call carried over an IP core or between analogue telephone adapters (ATAs):

```text
analogue terminal
 -> analogue loop/FXS interface
 -> ADC/codec
 -> packetisation
 -> RTP/IP network
 -> jitter buffer
 -> packet-loss handling / PLC
 -> decoder/DAC
 -> analogue terminal
```

If one end is a legacy PSTN exchange and the other a SIP gateway, combine the appropriate PSTN access model with one packet-media segment.

## 7.2 130–150 ms transatlantic RTT

A measured **130–150 ms packet RTT** is a sensible empirical profile for the IP transport component of a transatlantic path. If roughly symmetric, model about **65–75 ms transport delay in each direction** before endpoint processing.

Do not automatically convert this to a 130–150 ms one-way voice delay. Add separately:

- codec algorithm/frame delay;
- packetisation interval;
- gateway processing;
- jitter-buffer delay;
- any deliberate de-jitter margin.

This results in a larger mouth-to-ear or modem-to-modem one-way latency than half the packet RTT.

## 7.3 Packetisation

ITU-T V.152 specifies voice-band-data (VBD) operation over IP and uses RTP. If no packetisation interval is negotiated, it specifies **20 ms as the default for G.711 and G.726-32k** [V152].

Packetisation creates a very different error structure from a TDM PSTN. Losing one 20-ms RTP packet removes a contiguous **20 ms block of audio samples**, after which PLC or another recovery method decides what waveform the receiver sees.

## 7.4 Jitter and jitter buffers

Network jitter should be modelled as arrival-time variation, followed by a jitter-buffer algorithm. Important parameters include:

```yaml
rtp:
  one_way_base_delay_ms: 70
  jitter_distribution: ...
  packetization_ms: 20
  jitter_buffer:
    mode: fixed_or_adaptive
    target_ms: ...
  loss_rate: ...
  reordering_rate: ...
```

For voice-band data, adaptive behaviour that changes latency by dropping/inserting/resampling audio can be more damaging than a larger but constant latency.

V.152 therefore explicitly requires **end-to-end constant latency** in VBD mode [V152].

## 7.5 Packet loss and PLC

Do not convert IP packet loss into AWGN. Treat it as packet erasures and then model the actual receiver behaviour:

- repeat/hold;
- waveform extrapolation;
- silence insertion;
- speech-oriented PLC;
- modem/fax-suitable PLC;
- negotiated redundancy/FEC.

V.152 specifically says VBD implementations should consider packet-loss concealment appropriate to modem/fax modulations, as well as negotiated FEC/redundancy [V152].

## 7.6 Voice-processing functions harmful to modems

V.152 requires VBD mode to [V152]:

- use a codec that passes voice-band modulated signals with minimal distortion;
- maintain constant end-to-end latency;
- disable voice-activity detection (VAD);
- disable comfort-noise generation (CNG);
- disable DC-removal filters integral to the speech encoder;
- support G.711 A-law and mu-law as VBD codecs;
- consider appropriate echo-canceller operation and suitable loss concealment.

These should become explicit toggles in the channel emulator. A deliberately bad generic-VoIP profile can leave speech-oriented processing enabled; a standards-aware modem-passthrough profile should disable it.

## 7.7 Transcoding

A G.711 PSTN call that is transcoded through a low-bit-rate speech codec may become unusable for higher-speed modems even when speech remains intelligible. Keep codec transitions explicit:

```text
G.711 -> speech codec -> G.711
```

is not equivalent to

```text
G.711 -> packetise -> G.711
```

V.152 exists precisely to make voice-band-data transport over packet networks more controlled [V152]. V.150.1 defines modem-over-IP approaches including modem relay [V1501].

## 7.8 Clock error

G.711 specifies an 8-kHz sampling rate with a clock tolerance of ±50 ppm [G711]. Independent gateway clocks, jitter-buffer clock recovery and resampling can therefore be a useful additional modem stress primitive. Model this as sample-rate offset/resampling or occasional slips, not as an FDM-style carrier-frequency offset.

## 7.9 SIP/RTP presets

```yaml
VOIP_G711_good:
  codec: G711
  packetization_ms: 20
  one_way_ip_delay_ms: 70
  jitter: low
  jitter_buffer: fixed
  packet_loss: low
  vad: false
  cng: false
  dc_removal: false
  plc: modem_suitable
  transcoding: none

VOIP_G711_general_voice:
  codec: G711
  packetization_ms: 20
  jitter_buffer: adaptive
  vad: optional
  cng: optional
  plc: speech_oriented

VOIP_stress_loss:
  codec: G711
  packetization_ms: 20
  packet_loss: explicit_bursty
  plc: selectable

VOIP_transcoded_stress:
  codec_chain: [G711, low_bitrate_speech_codec, G711]
  packetization_ms: configurable
```

The user's observed 130–150 ms transatlantic RTT is a sensible starting value for a dedicated empirical `VOIP_transatlantic` preset, but it should remain a transport measurement rather than being presented as a universal SIP standard value.

---

# 8. Recommended simulator architecture

A two-direction model is preferable even if the first application only consumes one received audio stream, because echo and hybrid behaviour are intrinsically bidirectional.

```text
                       DIGITAL / PACKET CORE

 NTP A                                                         NTP B
   |                                                             |
 [loop A]                                                     [loop B]
   |                                                             |
 [hybrid A]---local echo path                          local echo---[hybrid B]
   |                                                             |
 [A/D filter]                                                [D/A filter]
   |                                                             |
 [G.711 enc]                                                  [G.711 dec]
   |                                                             |
   +-- PCM law conversion / RBS / tandems / ADPCM / RTP --------+
   |                                                             |
 [G.711 dec]                                                  [G.711 enc]
   |                                                             |
 [D/A filter]                                                [A/D filter]
   |                                                             |
 [hybrid A]                                                [hybrid B]
```

Suggested primitives:

```yaml
level_plan:
  domain: dBm0
  npt_A:
    impedance: ETSI_complex
    Li_dBr: +4
    Lo_dBr: -11
  npt_B:
    impedance: ...

loop:
  topology: distributed_rlgc
  length: ...
  gauge_sections: ...
  bridge_taps: ...
  loading_coils: ...

line_card:
  frequency_response: bounded_profile
  group_delay: bounded_profile
  analogue_noise: absolute_level
  longitudinal_balance: ...
  hybrid_balance_network: ...

pcm:
  law: A | MU
  exact_g711: true
  sample_rate_hz: 8000
  clock_ppm: ...

network:
  one_way_delay_ms: ...
  tandem_pcm_count: ...
  robbed_bit: ...
  adpcm: ...
  law_conversion: ...

echo:
  enabled: true
  THL_dB: ...
  RTD_ms: ...
  frequency_dependent: true

noise:
  network_absolute:
    level: ...
    unit: dBm | dBm0p | dBrnC0
    weighting: flat_3k | psophometric | c_message
    measurement_point: ...
  longitudinal_hum:
    fundamental_hz: 50 | 60
    harmonics: ...
    common_mode_level: ...
  impulses:
    rate: ...
    amplitude_distribution: ...
  relative_awgn_stress:
    enabled: false
    snr_db: 18

rtp:
  enabled: false
  packetization_ms: 20
  delay_ms: ...
  jitter: ...
  loss: ...
  jitter_buffer: ...
  plc: ...
```

---

# 9. Measurement strategy for the implementation

A channel emulator should expose **measurement points**, mirroring telecom practice. Suggested points:

```text
MP-A0  terminal-A analogue port
MP-A1  exchange side of loop A
MP-A2  digital samples after A codec
MP-N   digital network core
MP-B2  digital samples before B codec
MP-B1  exchange side of loop B
MP-B0  terminal-B analogue port
```

At each point the simulator should be able to report:

- signal RMS in dBm or dBm0;
- weighted/unweighted noise power;
- TNR through V.56bis 3-kHz-flat weighting;
- psophometric noise (`dBm0p`) for ITU profiles;
- C-message noise (`dBrnC`/`dBrnC0`) for U.S. profiles;
- frequency response and group delay;
- signal-to-total-distortion, separately from SNR;
- clipping/overload events;
- impulse counts above a configured threshold;
- echo-path THL and delay;
- RTP loss/late-loss/reordering statistics where applicable.

This separation matters because a modem can fail because of **quantisation, nonlinearity, echo, delay distortion or packet erasures even when an AWGN SNR number looks excellent**.

## 9.1 Calibrating generated noise

For a target absolute noise specification:

1. generate the desired stationary noise process at a convenient amplitude;
2. pass a copy through the required measurement filter (3-kHz flat, psophometric, C-message, etc.);
3. measure its power at the named reference point;
4. scale the source until the measured value equals the target;
5. inject that fixed-amplitude process into the channel;
6. do not re-normalise it per signal frame.

For induced hum, impulse noise and crosstalk, calibrate each component separately rather than hiding them inside the Gaussian floor.

---

# 10. Practical profile hierarchy

A useful test suite should contain **reality-oriented** and **stress-oriented** groups.

## 10.1 Reality-oriented

```text
EU-clean-digital
EU-long-loop
US-clean-digital
US-normal-EIA-LL2
US-long-unloaded
US-bridge-tap
US-loaded
EU-US-clean-PCM
EU-US-ADPCM-tandem
EU-US-satellite
VoIP-G711-VBD-good
VoIP-G711-transatlantic-130-150ms-RTT
```

## 10.2 Explicit stress tests

```text
relative-AWGN-18dB             # CHAN_SNR=18; deliberately non-calibrated
legacy-FDM-poor-TNR
poor-longitudinal-balance
strong-hum
impulse-noise-limit
bad-hybrid-low-THL
multiple-PCM-tandems
RBS-enabled
loaded-loop-both-ends
VoIP-bursty-loss
VoIP-adaptive-jitter-buffer
VoIP-speech-codec-transcode
```

The important rule is that stress profiles should be labelled as such rather than accidentally becoming the simulator's definition of a “normal PSTN”.

---

# 11. Key modelling conclusions

1. **Calibrate level before SNR.** A realistic channel needs dBm/dBm0/dBr reference points and a defined weighting filter. `CHAN_SNR=18` is useful only as a relative stress mechanism.

2. **The local loops and line cards dominate analogue spectral shaping in a digital PSTN.** A long digital trunk should not acquire old analogue-carrier impairments merely because of distance.

3. **Model G.711 exactly.** Quantisation/companding is signal dependent. Do not double-count it with an invented “codec noise” source.

4. **Treat G.712 filter/group-delay masks as design objectives and bounds.** They are useful profile limits, not typical measured transfer functions of every exchange.

5. **Keep noise units distinct.** V.56bis 3-kHz-flat noise/TNR, ITU psophometric `dBm0p`, and Bell `dBrnC0` are not interchangeable labels.

6. **North American access requires more topology options.** Bridge taps, loading coils and RBS deserve explicit primitives.

7. **International A-law/mu-law interworking is normally digital conversion.** Do not invent an analogue tandem unless the connection actually contains one.

8. **International delay/echo deserves explicit profiles.** V.56bis contains 35/80-ms domestic RTD cases and 100/150/200/700/1180-ms intercontinental cases, with explicit THL rather than a single AWGN waterfall.

9. **130–150 ms transatlantic IP RTT is not satellite-like in magnitude.** It is a useful modern IP profile, but classic GEO-associated V.56bis cases are around 700 ms RTD, with an exceptional double-satellite model at 1180 ms.

10. **Packet networks add a different impairment family.** Jitter, packet erasures, PLC, jitter-buffer adaptation, VAD/CNG and transcoding cannot be faithfully represented by adding analogue Gaussian noise.

---

# 12. Sources and standards

The following are the principal sources used for this report.

[V56bis]: https://www.itu.int/rec/T-REC-V.56bis/en "ITU-T V.56bis — Network transmission model for evaluating modem performance over 2-wire voice-grade connections"

[G712]: https://www.itu.int/rec/T-REC-G.712/en "ITU-T G.712 — Transmission performance characteristics of pulse code modulation channels"

[Q552]: https://www.itu.int/rec/T-REC-Q.552/en "ITU-T Q.552 — Transmission characteristics at 2-wire analogue interfaces of digital exchanges"

[G711]: https://www.itu.int/rec/T-REC-G.711/en "ITU-T G.711 — Pulse code modulation (PCM) of voice frequencies"

[G100]: https://www.itu.int/rec/T-REC-G.100/en "ITU-T G.100 — Definitions used in transmission recommendations"

[V2]: https://www.itu.int/rec/T-REC-V.2/en "ITU-T V.2 — Power levels for data transmission over telephone lines"

[G802]: https://www.itu.int/rec/T-REC-G.802/en "ITU-T G.802 — Interworking between networks based on different digital hierarchies and speech encoding laws"

[G114]: https://www.itu.int/rec/T-REC-G.114/en "ITU-T G.114 — One-way transmission time"

[V152]: https://www.itu.int/rec/T-REC-V.152/en "ITU-T V.152 — Procedures for supporting voice-band data over IP networks"

[V1501]: https://www.itu.int/rec/T-REC-V.150.1/en "ITU-T V.150.1 — Modem-over-IP networks"

[ETSI201188]: https://www.etsi.org/deliver/etsi_eg/201100_201199/201188/01.02.01_50/eg_201188v010201m.pdf "ETSI EG 201 188 V1.2.1 — PSTN analogue NTP characteristics"

[ETSI101388]: https://www.etsi.org/deliver/etsi_ts/101300_101399/101388/01.04.01_60/ts_101388v010401p.pdf "ETSI TS 101 388 V1.4.1 — Access transmission systems / metallic access cable models"

[RUS1755]: https://www.govinfo.gov/content/pkg/CFR-2017-title7-vol11/pdf/CFR-2017-title7-vol11-part1755.pdf "7 CFR Part 1755 — RUS telecommunications standards/specifications, including digital switching/DLC transmission requirements"

[BSP331850505]: https://www.telephonecollectors.info/index.php/browse/bsps-bell-system/by-division-number/transmission-testing/331-division-transmission-noise-testing/8185-331-850-505-i6/file "Bell System Practice 331-850-505, Issue 6 (1975) — Noise measurements on 2-wire subscriber loops"

[FCC68]: https://www.govinfo.gov/content/pkg/CFR-1999-title47-vol3/pdf/CFR-1999-title47-vol3-part68.pdf "47 CFR Part 68 (1999 edition) — Connection of terminal equipment to the telephone network"

[TELCORDIA507]: https://telecom-info.njdepot.ericsson.net/site-cgi/ido/docs.cgi?DOCUMENT=GR-507&ID=SEARCH "Telcordia/Ericsson catalogue entry for GR-507, successor to TR-NWT-000507 LSSGR Transmission Section 7"

[RFC3261]: https://www.rfc-editor.org/rfc/rfc3261.html "RFC 3261 — SIP"

[RFC3550]: https://www.rfc-editor.org/rfc/rfc3550.html "RFC 3550 — RTP"

[RFC3551]: https://www.rfc-editor.org/rfc/rfc3551.html "RFC 3551 — RTP audio/video profile; PCMU/PCMA payloads"

---

## Notes for future refinement

The highest-value next step would be to turn this report into a machine-readable profile set and validation harness. In particular:

- import the complete V.56bis Annex A 100-Hz loop tables rather than only the selected values above;
- calculate arbitrary PE05/EIA loop networks from RLCG data and physical bridge/loading topology;
- build G.712 mask-compliant filter families with randomised-but-bounded realisations rather than using the mask edge itself;
- implement exact A-law/mu-law and law-conversion tables;
- implement C-message, psophometric and 3-kHz-flat measurement filters;
- define calibrated measurement points and telecom-level unit tests;
- add V.56bis network-combination presets directly from Tables 1a/1b;
- add a packet-event trace model for RTP jitter/loss rather than reducing packet behaviour to a scalar quality number.
