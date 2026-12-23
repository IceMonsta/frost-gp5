# Source acknowledgments

Frost's hardware adapter follows [OpenGP5](https://github.com/OpenGP5/OpenGP5) interfaces/examples. The pinned platform is recorded in `dependencies.lock.json`. Copied API headers under `tests/stubs/` and controller/display adaptations retain the OpenGP5 MIT notice below. The dependency retains its own license. The controller API test header was refreshed to OpenGP5 ce8417c (0.2.1-alpha). The IR link (`firmware/controller/ir_link.h`, `firmware/dsp/ir_link.h`, `tools/platform_compat.py patch_ir_link`) ports OpenGP5 0.5.5-alpha (7868e6d) audio-link code: its SPI-slave DMA driver, exchange handler, DSP SPI 1 framing/setup and loader hand-over behavior, under the same MIT notice.

Native NAM research kernels, archived separately from the product source, were locally implemented during research using NAM-to-Zoom and NeuralAmpModelerCore as references. Official NAM Core/Eigen/AudioDSPTools are not linked or vendored into this standalone host/embedded build. The broader research workspace retains its source pins and independent reference tests.

The optional 48 kHz native profile builds the MIT-licensed [OpenGP5 NAM-Loader](https://github.com/OpenGP5/NAM-Loader) A2-Lite kernel, block packing and cabinet convolver from the revision pinned in `tools/build_native_nam_baseline.py`. The source and its license are staged outside Frost. The firmware builder retains the NAM-Loader notice beside the resulting image. The website's `web/native/nam.js` is OpenGP5's browser converter for the same capture format, and `web/native/cab.js` follows NAM-Loader's `tools/make_cab.py`. Both are MIT licensed.

Integer arithmetic in the separately archived native quantized research derives from the Thomas Hammer MIT nam-core 0.15.6 reference inspected during research, with locally authored M4 kernels, delay retiming and rate conversion. It is not the original Zoom kernel. The original JavaScript bundle, converters/calibration and private generated capture banks are not distributed in this snapshot. The MIT notices below apply to those adaptations.

The default hardware diagnostic uses a locally generated synthetic FIR, not a cabinet capture. No trained NAM weights, stock firmware or user IR assets are bundled. Historical migration records are retained outside the product source tree.

## Optional USB audio and BLE MIDI drivers

The `OpenGP5Media` pin in `dependencies.lock.json` identifies the OpenGP5 1.2.0
sources used by `tools/media_compat.py` (the 1.0 drivers; 1.2.0 changed only
the playback resampler, which takes about half the time): USB composite descriptors, USB
isochronous hardware driver, clock-following resampler, radio/BLE MIDI stack,
protocol framing, log and formatting helpers. These MIT-licensed sources are
copied only into an external build stage. Frost adapts their names, ordinary
RAM placement, MIDI parser isolation and USB-only loader rule, and integrates
them with its existing IR transport and float/master output path. The media
profile also ports the upstream SPI DMA error-flag recovery rule. The OpenGP5
MIT notice below applies. No vendor radio library or stock firmware is linked.

## Built-in cabinet impulse response

Release firmware images embed one cabinet impulse response as the built-in cabinet (CAB 00): **"Cookie Monster"** (`01-cookie-monster.wav`) from the **Jesters Brutal Pack 1.0** by Jesters, released under **CC0 1.0** (public domain dedication). Frost obtained it from OrbitCab by Darwin's Cat (`github.com/darwinscat/orbitcab`, `resources/ir/`), whose asset ledger (`docs/ASSET-LICENSES.md`) recorded the pack's CC0 grant; that repository is no longer online. The original WAV is attached to the [v0.1.1 release](https://github.com/freelender/frost-gp5/releases/tag/v0.1.1) (SHA-256 `48b4e8dc8bde8595f8b8153128e99debd981c30b2b7a427e8bf8f3db0a84f49f`). For the firmware it is resampled to 48 kHz and trimmed to 512 taps: `assets/cabinet/cookie-monster-512-48k.cab` in this source tree. CC0 requires no attribution; this credit is given with thanks. The WAV itself is not part of this source tree.

MIT License

Copyright (c) 2026 the OpenGP5 contributors

Copyright (c) 2026 the NAM Loader contributors

Copyright (c) 2026 Aleksandar Vukasinovic

Copyright (c) 2026 Thomas Hammer

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## VERBITY2 effect (Airwindows Verbity2)

The VERBITY2 effect (effects/verbity2/) is adapted from Airwindows Verbity2 by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original five-group Householder topology and parameter meanings, retargeted to the GP-5 shared int16 delay ring at 22,050 Hz in float32, without the original floating-point dither. The original MIT header is retained in effects/verbity2/verbity2.h, with the full text below.

MIT License

Copyright (c) 2023 Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.


## CLEARCOAT effect (Airwindows ClearCoat)

The CLEARCOAT effect (effects/clearcoat/) is adapted from Airwindows ClearCoat by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original sixteen-line, four-group Householder topology and its seventeen room tables (line lengths), retargeted to the GP-5 shared int16 delay ring at 44,100 Hz in float32 with normalized (orthogonal) mixing matrices, a sine-free SubTight and without the original floating-point dither. The original MIT header is retained in effects/clearcoat/clearcoat.h, with the full text below.

MIT License

Copyright (c) 2011 Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## FRACTURE effect (Airwindows Fracture2)

The FRACTURE effect (effects/fracture/) is adapted from Airwindows Fracture2 by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original sine wavefolder with its threshold and up to four "fracture" stages (x(1+|x|)), in float32 with a polynomial sine instead of the library call, adds first-order antiderivative anti-aliasing, a one-pole tone filter and output makeup, and drops the original floating-point dither. The original MIT attribution is retained in effects/fracture/fracture.c, with the full text below.

MIT License

Copyright (c) Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.


## AUTOPAN effect (Airwindows AutoPan)

The AUTOPAN effect (effects/autopan/) is adapted from Airwindows AutoPan by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original sine panner with a random drift of the speed at the end of each cycle and the phase offset between the two sides, rebuilt on Frost's mono-plus-side stereo path with a 32-bit phasor and a polynomial sine; the pan-law control is dropped. The original MIT attribution is retained in effects/autopan/autopan.c, with the full text below.

MIT License

Copyright (c) 2016 Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## PITCHDLY effect (Airwindows PitchDelay)

The PITCHDLY effect (effects/pitchdly/) is adapted from Airwindows PitchDelay by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's variable-speed write head, the two crossfaded read taps that shift the pitch of the repeats, the sine-clipped regeneration and the band-pass in the feedback loop and on the output, rebuilt for the GP-5 as a mono effect on a 16,384-word int16 ring of the delay workspace at 22,050 Hz, with polynomial sine and tangent. The original MIT attribution is retained in effects/pitchdly/pitchdly.c, with the full text below.

MIT License

Copyright (c) 2016 Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## BASSDRV effect (Airwindows BassDrive)

The BASSDRV effect (effects/bassdrv/) is adapted from Airwindows BassDrive by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's four bands (presence, high, mid, low) with their gains and fixed band filters run as two alternating banks, the sine soft clips and the final drive; it runs mono in float, with each band filter factored into second-order sections, a polynomial sine and an added output level.

MIT License

Copyright (c) 2016 Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## POINT effect (Airwindows Point)

The POINT effect (effects/point/) is adapted from Airwindows Point by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's fast and slow envelope followers in two alternating banks and the gain from their ratio; it runs mono in float, with the ratio taken by a reciprocal estimate instead of a division, the gain held to 8, the input trim replaced by an output level.

MIT License

Copyright (c) Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## GATELOPE effect (Airwindows Gatelope)

The GATELOPE effect (effects/gatelope/) is adapted from Airwindows Gatelope by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's threshold, the opening and closing low-pass and high-pass corners and the two alternating filter banks; it runs mono in float, with the corners kept as the high-pass corner and the gap above it, the band shut once the gap is under 1e-4 and the threshold knob cubed.

MIT License

Copyright (c) Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## POWERSAG effect (Airwindows PowerSag2)

The POWERSAG effect (effects/powersag/) is adapted from Airwindows PowerSag2 by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's gain rule (the window's square root over its running sum, held to 1) and its inverse/wet control; it runs mono in float, with the running sum replaced by a one-pole average of the same centre of mass, the division by a reciprocal estimate, and an added output level.

MIT License

Copyright (c) Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## NASTY effect (Airwindows PitchNasty)

The NASTY effect (effects/nasty/) is adapted from Airwindows PitchNasty by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's loop, written at normal speed and read at the shifted speed, its seam handling (the jump to the sample at the write head and the slide back as the two signals agree), its whole-semitone loop length around middle C and its feedback; it runs mono in float on a 16-bit ring with a whole-sample loop, the feedback capped at 0.98, the division by a reciprocal estimate, and an output level on the whole output.

MIT License

Copyright (c) Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## ENSEMBLE effect (Airwindows ChorusEnsemble)

The ENSEMBLE effect (effects/ensemble/) is adapted from Airwindows ChorusEnsemble by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's four voices at one to four times the base delay swept a radian apart, their 3-point read with its curvature term, the air stage and the dry/wet mix; it runs mono in float on a 16-bit ring, with the base delay limited to 400 samples and the four sines taken from one rotating sine and cosine pair.

MIT License

Copyright (c) Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.

## FLUTTER effect (Airwindows Flutter2)

The FLUTTER effect (effects/flutter/) is adapted from Airwindows Flutter2 by Chris Johnson (Airwindows), MIT licensed. The adaptation keeps the original's sine-swept delay, its depth and speed curves, the new random share of the speed each cycle and the dry/wet mix; it runs mono in float on a 16-bit ring, with a polynomial sine and its own random generator.

MIT License

Copyright (c) Airwindows (Chris Johnson)

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING WITHOUT LIMITATION THE IMPLIED WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR ITS USE AND OTHER DEALINGS IN THE SOFTWARE.
