# Reverb

Status: **implemented experimental**, stable type ID **8**, mono 48 kHz. An original fixed small network, not an emulation of a particular room or commercial pedal. The playable ADC profile is documented in the firmware build guide.

| Parameter | Range | Default | Pedal detent |
| --- | --- | --- | --- |
| DECAY | 0–0.95 normalized feedback | 0.75 | 0.025 |
| DAMP | 0–1 normalized damping | 0.5 | 0.025 |
| MIX | 0–1 linear dry/wet | 0.25 | 0.025 |
| QUALITY | 0 = STD, 1 = HQ (stepped) | 0 (STD) | — |

QUALITY selects the network rate. **HQ** (1) is the full-rate network described here. **STD** (0, the default) runs the same FDN at 24,000 Hz inside the first half of each existing line partition (primes near half the HQ lengths, half-length input diffusers, two-step one-pole coefficients, half-band interpolation back to 48 kHz — the same scheme as SPACE's half-rate modes), at roughly half the DSP cost; its tail loses the octave above ~10 kHz and tracks HQ's level within ~3 dB on broadband material. QUALITY is stepped (no smoothing): changing it restarts the tail. Presets written before QUALITY existed store 0 in that slot and load as STD with DECAY/DAMP/MIX untouched.

Two serial input all-pass diffusers of 149/211 samples (gains `+0.6`/`-0.6`: read `d`, output `o = d - g * input`, store `input + g * o`) smear the high-passed excitation before it enters a four-line feedback delay network of 1,009/1,153/1,289/1,423 samples. Per line, read `d` (lines 0 and 2 read through modulated taps at `length - 12 ± 10` samples, opposite phases of a fixed ~0.6 Hz parabolic-triangle LFO, linearly interpolated; lines 1 and 3 read at their exact length), update low-pass state `h += (1 - 0.95 * DAMP) * (d - h)`, low-shelf the feedback below 300 Hz (amount `1 - g_i`), and scale it by `g_i = DECAY^(L_i/1218.5)` for line length `L_i` (mean 1,218.5 samples), so every line decays at the same dB-per-second rate instead of the longest line ringing on alone. The four scaled feedbacks are cross-coupled through a strictly orthogonal 4x4 Hadamard mix (0.5 scale) with `0.25 * diffused_input` added to every line, and the output taps alternate in sign: `wet = 0.25 * (fb0 - fb1 + fb2 - fb3)` over the shelved feedbacks. All stored samples and final wet output are limited to ±16. Output is `(1-MIX) * dry + MIX * wet`.

DECAY is not a calibrated RT60 in seconds; DAMP is not a calibrated cutoff in Hz. Higher DAMP attenuates high frequencies inside comb feedback, while the independent feedback bass shelf shortens low-frequency decay. A two-pole 180 Hz high-pass filters excitation before the diffusers; the dry path is unaffected. DECAY 0 disables FDN feedback (`g_i = 0`), but the input diffusers still feed the lines, so a short feedforward tail still exists. The Hadamard mix is energy-preserving, so loop stability is set by the per-line `g_i < 1` exactly as before. Fixed feed-in/averaging gains are part of the algorithm; there is no automatic level compensation as decay changes. Rails protect storage/wet output but can add distortion under high input or feedback. Dry input remains separate; physical levels/headroom remain unqualified.

The first wet impulse arrival is at 997 samples (about 22.6 ms at the fixed rate: the shortest modulated tap while the LFO rises from zero), an algorithmic property rather than a measured pedal latency. This is a fixed mono topology without adjustable pre-delay, room size/type, stereo or freeze; the tap modulation is fixed inside the network, with no parameter. The existing three-parameter protocol/editor exposes its controls without changing wire frames. No acoustic realism or production audio-quality claim is made.

One exclusive caller-owned `FrostReverb` is admitted per chain: 5,234 floats, six position/valid counter pairs and four damping states plus the shared model state = **21,232 bytes** on the tested host/target. Cold-bind using `frost_chain_bind_reverb` before configuring reverb. Chain init detaches it. Null/unbound memory or a second reverb rejects the complete cold/live route atomically. Storage must outlive the chain and remain at its final address; never share it between chains or copy initialized state. Hardware reserves it in GP5_LARGE alongside delay/modulation; hosts supply static storage. The instance stores just a pointer.

Reset clears sixteen scalar fields, not 5,234 samples. Each tap returns zero until the newly written history covers that tap's delay, so old/uninitialized contents cannot return after reset or wrap. There is no allocation, blocking or IO in processing; the only transcendental functions are one `log2` and four `exp2` evaluations when DECAY moves more than the 0.001 cache step from the value the gains were computed for (settled DECAY pays none). The modulation LFO is a parabolic triangle advanced by a constant step (no sine, no division), and the modulated taps are linear interpolations. All loops have fixed four/six-line bounds. Startup platform zeroing is separate and physically unqualified.

KEEP_HISTORY continues the network behind a dry bypass, hiding rather than spilling the tail; re-enable can reveal retained history. Cold CUT_AND_SUSPEND fades to exact dry within 128 valid samples, invalidates the network and skips kernels until enabled; re-enable starts empty. Route/fault resets invalidate tails. There is no cross-preset or routing spillover.

```sh
python tools/chain_wav.py input.wav reverb.wav --effects chorus delay reverb ir --reverb 0.85 0.6 0.25 --tail-seconds 5
```

Explicit tail silence is 0–30 seconds, default 0; no automatic infinite-tail completion is claimed. On the generic pedal menu choose REVERB through TYPE and edit DECAY/DAMP/MIX via PARA. Default routing, legacy diagnostic IDs, selected-only footswitch behavior, Frost logo and blue theme remain unchanged. The compatibility diagnostic profile's inactive REV row is not mapped to this new effect; generic TYPE selection is the actual editable path.

See [validation/resource limits](../../docs/Build%20Firmware.md) for analytic/reference, damping/decay, independent-state, resource, bypass/route/fault, WAV and real wire/editor checks. Physical CPU, deadline, stack, latency and listening qualification remain open. Full NAM plus any five effects is unproven.

See [project plan](../../docs/Build%20Firmware.md) and [custom-effect guidelines](../../docs/Build%20Firmware.md). This JSON status file is documentation, not a runtime loader.
