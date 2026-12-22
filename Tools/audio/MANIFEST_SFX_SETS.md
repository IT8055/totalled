# TOTALLED alternative sound-effect sets

Set B (MELLOW, `out_b/`) and set C (RETRO, `out_c/`). Each replaces the same 28 sounds as set A (ARCADE, `out/`) under the same file names.
All files 48 kHz, 16-bit PCM, same channel count as set A. Regenerate: `python Tools/audio/build_sets.py` (`--set b|c`, `--only <text>`, `--report`).
Synthesis is seeded from the file name plus the set letter, so rebuilds are bit-identical. Code: `sounds_set_b.py`, `sounds_set_c.py`, `sets_common.py`.

Seam ratio = |last sample - first sample| divided by the RMS sample-to-sample step (near 1 or below means no click at the wrap). Loops are loudness-matched to -14 LUFS (ffmpeg ebur128). One-shots are peak-normalised to the same peak as set A. Orig columns are set A's values for the same file. `>5 kHz` and `>8 kHz` are the shares of spectral energy above those frequencies (set B is low-passed at 4.5 kHz, 6th order; set C at 7.5 kHz, 8th order). Drop-in check lists any rule that is outside its limit (duration +-20%, channels, RMS within -3/+2 dB for B and -2/+2 dB for C, loop seam, LUFS); `ok` means none.

## Set B (MELLOW)

| File | Dur (s) | Orig dur | Loop | Ch | Peak dBFS | RMS dBFS | Orig RMS | Centroid Hz | Orig centroid | <200 Hz | >5 kHz | >8 kHz | Seam / LUFS | Drop-in check | How it was made |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| tally_tick.wav | 0.035 | 0.035 | no | 1 | -1.0 | -14.0 | -13.3 | 466 | 1258 | 0% | 0.0% | 0.00% | - | ok | Very soft low woodblock tick: 400-540 Hz bending sine, 7 ms decay, faint low-passed click; 35 ms. |
| tally_coin.wav | 0.250 | 0.250 | no | 1 | -1.0 | -17.5 | -18.5 | 1068 | 2427 | 0% | 0.0% | 0.00% | - | ok | Two soft kalimba tines G5 then C6, 50 ms apart, round and short. |
| tally_item.wav | 0.500 | 0.500 | no | 1 | -1.0 | -14.8 | -15.7 | 711 | 1742 | 0% | 0.0% | 0.00% | - | ok | Wood tap, then a marimba C5 G5 E5 chord rolled 20 ms apart with a kalimba C6 on top. |
| tally_item_big.wav | 0.900 | 0.900 | no | 1 | -1.0 | -14.4 | -15.4 | 916 | 2700 | 0% | 0.0% | 0.00% | - | ok | Wood tap, rising marimba arpeggio C5 E5 G5 C6 (70 ms apart), felt-piano C5+G5 hold, soft kalimba sprinkle. |
| bonus_small.wav | 0.400 | 0.400 | no | 1 | -1.0 | -13.8 | -14.8 | 790 | 2107 | 0% | 0.0% | 0.00% | - | ok | Three marimba notes C5 E5 G5, short, short, then a held top note. |
| bonus_big.wav | 1.200 | 1.200 | no | 2 | -1.0 | -14.1 | -14.4 | 673 | 1859 | 0% | 0.0% | 0.00% | - | ok | Marimba arpeggio C4 E4 G4 C5 E5 G5, then a felt-piano C major chord with a soft pad and a warm damped reverb. |
| multiplier_up.wav | 0.600 | 0.600 | no | 1 | -1.0 | -14.8 | -15.8 | 674 | 2008 | 0% | 0.0% | 0.00% | - | ok | Smooth sine glissando 260 to 1047 Hz in 0.38 s with a soft attack, landing on a marimba C5 with a C4 under it. |
| reel_spin_loop.wav | 1.000 | 1.000 | yes | 1 | -1.7 | -13.4 | -15.2 | 580 | 1531 | 15% | 0.0% | 0.00% | seam 2.40, -14.0 LUFS | ok | Periodic 1 s gentle loop (integer cycles per second): low band-noise whirr, 60 Hz soft motor stack, 12 soft wood thumps. |
| reel_stop.wav | 0.300 | 0.300 | no | 1 | -1.0 | -14.3 | -15.3 | 503 | 1167 | 9% | 0.0% | 0.00% | - | ok | Soft low thump (150 to 62 Hz) followed by a marimba C5 and a faint G5. |
| jackpot.wav | 4.000 | 4.000 | no | 2 | -1.0 | -16.4 | -16.5 | 357 | 1004 | 50% | 0.0% | 0.00% | - | ok | Marimba run C4..G6 (12 notes), 3 s soft kalimba cascade, felt-piano G-G-G-C fanfare, held C chord with pad and C2 root, marimba rolls, damped reverb. |
| coin_cascade_loop.wav | 1.500 | 1.500 | yes | 1 | -1.2 | -14.0 | -17.6 | 960 | 6996 | 0% | 0.0% | 0.00% | seam 0.55, -14.0 LUFS | RMS +3.6 dB | Circular placement of 70 soft kalimba/marimba tinks (520-1570 Hz) over a low murmuring noise bed: 1.5 s seamless loop. |
| medal_bronze.wav | 1.000 | 1.000 | no | 2 | -1.0 | -16.9 | -16.3 | 342 | 701 | 1% | 0.0% | 0.00% | - | ok | Marimba G3 pickup then a felt-piano C major triad (C4 E4 G4); modest, light reverb. |
| medal_silver.wav | 1.500 | 1.500 | no | 2 | -1.0 | -15.7 | -16.6 | 484 | 978 | 0% | 0.0% | 0.00% | - | ok | Marimba run C4 E4 G4 into a felt-piano C-E-G-C chord with a marimba ring and a few kalimba notes. |
| medal_gold.wav | 2.000 | 2.000 | no | 2 | -1.0 | -16.6 | -17.6 | 346 | 1500 | 24% | 0.0% | 0.00% | - | ok | Marimba ascent C4 E4 G4 C5, wide felt-piano chord C3-G4, soft pad, six kalimba sparkles. |
| medal_platinum.wav | 2.500 | 2.500 | no | 2 | -1.0 | -16.9 | -16.2 | 270 | 1435 | 64% | 0.0% | 0.00% | - | ok | Seven-note marimba climb C3..C5, huge felt-piano chord with pad, C2 sub root, ten kalimba sparkles, long damped reverb. |
| new_best.wav | 1.500 | 1.500 | no | 2 | -1.0 | -16.1 | -17.1 | 629 | 3762 | 0% | 0.0% | 0.00% | - | ok | Rising pentatonic marimba/kalimba run C4..C6 (11 notes, 55 ms apart) into a felt C5/E5/G5 ring with C4 and pad, soft sparkles. |
| fail.wav | 1.500 | 1.500 | no | 1 | -1.0 | -10.0 | -11.2 | 202 | 873 | 79% | 0.0% | 0.00% | - | ok | Gentle falling low horn: soft harmonic stack at E3-Eb3-D3 then a sagging Db3 with slow vibrato, slow-opening low-pass 'wah' on each note. |
| ui_move.wav | 0.060 | 0.060 | no | 1 | -1.0 | -12.7 | -13.4 | 546 | 1369 | 0% | 0.0% | 0.00% | - | ok | 60 ms soft wood-marimba tap on C5, 2 ms attack. |
| ui_select.wav | 0.150 | 0.150 | no | 1 | -6.0 | -14.0 | -12.5 | 767 | 1863 | 0% | 0.0% | 0.00% | - | ok | Two soft marimba notes C5 then G5 (rising), 150 ms. |
| ui_back.wav | 0.150 | 0.150 | no | 1 | -6.0 | -14.4 | -12.9 | 303 | 725 | 0% | 0.0% | 0.00% | - | ok | Two soft marimba notes G4 then C4 (falling, lower and duller than select), 150 ms. |
| countdown_beep.wav | 0.200 | 0.200 | no | 1 | -9.0 | -11.6 | -10.8 | 403 | 1046 | 0% | 0.0% | 0.00% | - | ok | 200 ms G4 sine beep with a faint third harmonic, 8 ms soft attack, flat top. |
| countdown_go.wav | 0.500 | 0.500 | no | 1 | -1.0 | -15.1 | -14.3 | 659 | 2090 | 0% | 0.0% | 0.00% | - | ok | 500 ms marimba C5/E5/G5 chord with a felt C5 and a C6 on top: higher and longer than the beep. |
| detonate_ready.wav | 0.700 | 0.700 | no | 1 | -1.0 | -12.6 | -13.6 | 563 | 1959 | 0% | 0.0% | 0.00% | - | ok | Three rising soft sine alarm sweeps (300 to 600 Hz, mild FM, 200 ms each, soft gate open ~60% of each sweep) ending on a marimba C5 ding. |
| pickup.wav | 0.300 | 0.300 | no | 1 | -1.0 | -14.7 | -15.7 | 545 | 2558 | 0% | 0.0% | 0.00% | - | ok | Soft collect: marimba G4 then C5 60 ms apart plus a quiet kalimba G5. |
| engine_loop.wav | 1.000 | 1.000 | yes | 1 | -6.5 | -12.1 | -12.6 | 115 | 236 | 93% | 0.0% | 0.00% | seam 1.72, -14.0 LUFS | ok | Exactly periodic (1 s) smooth engine: 110 Hz firing stack with steep roll-off + 55 Hz half-order, faint low chuff, integer-rate wobble, low-passed at 900 Hz. |
| boost.wav | 0.800 | 0.800 | no | 1 | -3.0 | -11.8 | -10.3 | 527 | 1070 | 21% | 0.1% | 0.00% | - | ok | Soft nitro swell: 110 to 440 Hz stacked sine rising, noise band sweeping 200 Hz to 1.8 kHz, sub thump, slow 120 ms attack; 800 ms. |
| slowmo_in.wav | 0.600 | 0.600 | no | 1 | -1.0 | -16.3 | -15.3 | 535 | 978 | 48% | 0.0% | 0.00% | - | ok | Falling low whoosh: band noise sweeping 1.8 kHz to 150 Hz, 500 to 60 Hz sine sweep, soft sub thump; 600 ms. |
| slowmo_out.wav | 0.500 | 0.500 | no | 1 | -1.0 | -18.6 | -18.4 | 749 | 1551 | 24% | 0.1% | 0.00% | - | ok | Rising low whoosh: band noise sweeping 150 Hz to 2 kHz plus a 70-500 Hz sine sweep, quick cut at the peak; 500 ms. |

## Set C (RETRO)

| File | Dur (s) | Orig dur | Loop | Ch | Peak dBFS | RMS dBFS | Orig RMS | Centroid Hz | Orig centroid | <200 Hz | >5 kHz | >8 kHz | Seam / LUFS | Drop-in check | How it was made |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| tally_tick.wav | 0.035 | 0.035 | no | 1 | -1.0 | -13.3 | -13.3 | 1229 | 1258 | 1% | 1.9% | 0.00% | - | ok | Tiny E5 25% pulse blip (7 ms decay, 3-bit steps) with a 4 ms noise-channel tick; 35 ms. |
| tally_coin.wav | 0.250 | 0.250 | no | 1 | -1.0 | -17.2 | -18.5 | 1783 | 2427 | 0% | 4.2% | 0.03% | - | ok | Classic two-note coin blip: 50% pulse B5 for 50 ms then E6 with a decay. |
| tally_item.wav | 0.500 | 0.500 | no | 1 | -1.0 | -15.4 | -15.7 | 1546 | 1742 | 0% | 3.2% | 0.00% | - | ok | Noise thunk plus triangle drop, then a fast 25% pulse arpeggio C5 E5 G5 C6 and a decaying C6 tail. |
| tally_item_big.wav | 0.900 | 0.900 | no | 1 | -1.0 | -15.4 | -15.4 | 478 | 2700 | 73% | 0.7% | 0.00% | - | ok | Noise thunk, five-note rising arpeggio C5 E5 G5 C6 E6 (20 ms each), then a 60 Hz arpeggiated C chord hold with a C3 triangle bass. |
| bonus_small.wav | 0.400 | 0.400 | no | 1 | -1.0 | -14.8 | -14.8 | 1400 | 2107 | 0% | 1.5% | 0.00% | - | ok | Three pulse notes C5 E5 G5 (12.5% duty for the two short ones, 25% for the last), each with a stepped decay. |
| bonus_big.wav | 1.200 | 1.200 | no | 2 | -1.0 | -14.4 | -14.4 | 1524 | 1859 | 13% | 2.4% | 0.01% | - | ok | Six-note 25% pulse fanfare C5 E5 G5 C6 E6 G6, then a 50 Hz arpeggiated C chord with 12.5% pulse octave, C3 triangle bass and a noise crash; stereo by 11 ms delay. |
| multiplier_up.wav | 0.600 | 0.600 | no | 1 | -1.0 | -14.8 | -15.8 | 1524 | 2008 | 2% | 3.2% | 0.00% | - | ok | 25% pulse slide 330 to 1568 Hz in 0.38 s (60 Hz pitch steps), landing on a C6 / C5 two-voice blip. |
| reel_spin_loop.wav | 1.000 | 1.000 | yes | 1 | -1.4 | -14.3 | -15.2 | 1196 | 1531 | 32% | 3.4% | 0.07% | seam 0.26, -14.0 LUFS | ok | Periodic 1 s loop: 120 Hz 12.5% pulse motor gated 16 times a second, 55 Hz triangle, 4.8 kHz-clock noise rustle, 16 noise ticks. |
| reel_stop.wav | 0.300 | 0.300 | no | 1 | -1.0 | -15.3 | -15.3 | 1418 | 1167 | 22% | 4.0% | 0.00% | - | ok | Noise thunk with a triangle drop, then a C6 25% pulse ding with a quieter G6 on top. |
| jackpot.wav | 4.000 | 4.000 | no | 2 | -1.0 | -16.5 | -16.5 | 1264 | 1004 | 15% | 4.1% | 0.02% | - | ok | Rising 25% pulse run (12 notes), 3 s of 12.5% pulse coin blips with a rate ramp, G-G-G-C fanfare, 50 Hz arpeggio chord hold with vibrato, triangle bass, noise crashes; stereo by 11 ms delay. |
| coin_cascade_loop.wav | 1.500 | 1.500 | yes | 1 | -1.0 | -15.8 | -17.6 | 1907 | 6996 | 0% | 5.0% | 0.01% | seam 0.59, -14.1 LUFS | ok | Circular placement of 80 short 12.5% / 25% pulse blips (520-2100 Hz, 15-35 ms decay) over a faint periodic noise bed: 1.5 s seamless loop. |
| medal_bronze.wav | 1.000 | 1.000 | no | 2 | -1.0 | -15.3 | -16.3 | 590 | 701 | 20% | 0.7% | 0.00% | - | ok | 25% pulse G4 pickup then an arpeggiated C major triad (C4 E4 G4) with a C3 triangle bass; modest. |
| medal_silver.wav | 1.500 | 1.500 | no | 2 | -1.0 | -15.7 | -16.6 | 744 | 978 | 20% | 1.2% | 0.00% | - | ok | 25% pulse run C5 E5 G5 into an arpeggiated C-E-G-C chord with a C3 bass and a light noise tick. |
| medal_gold.wav | 2.000 | 2.000 | no | 2 | -1.0 | -17.0 | -17.6 | 456 | 1500 | 70% | 1.1% | 0.00% | - | ok | Four-note run C5 E5 G5 C6, wide arpeggio chord with a 12.5% octave voice, C2 triangle bass, noise crash. |
| medal_platinum.wav | 2.500 | 2.500 | no | 2 | -1.0 | -16.2 | -16.2 | 667 | 1435 | 64% | 2.3% | 0.01% | - | ok | Seven-note run C4..C6, huge 6-note arpeggio chord with vibrato and a 12.5% octave voice, C2 triangle bass, long noise crash. |
| new_best.wav | 1.500 | 1.500 | no | 2 | -1.0 | -16.7 | -17.1 | 577 | 3762 | 0% | 1.5% | 0.00% | - | ok | Rising pentatonic 12.5% pulse run C5..C7 (11 notes, 45 ms apart) into a 60 Hz arpeggio C5 E5 G5 C6 ring with C4 triangle and sparkle blips. |
| fail.wav | 1.500 | 1.500 | no | 1 | -1.0 | -10.2 | -11.2 | 471 | 873 | 37% | 0.6% | 0.00% | - | ok | Descending 25% pulse 'wah' E4-Eb4-D4 (with a triangle octave below) then a Db4 that slides down with 5.5 Hz vibrato and fades. |
| ui_move.wav | 0.060 | 0.060 | no | 1 | -1.0 | -13.4 | -13.4 | 1235 | 1369 | 0% | 1.8% | 0.00% | - | ok | 60 ms 25% pulse blip at E5 with stepped decay. |
| ui_select.wav | 0.150 | 0.150 | no | 1 | -6.0 | -12.5 | -12.5 | 1102 | 1863 | 0% | 1.9% | 0.00% | - | ok | Two 50% pulse blips C5 then G5 (rising), 150 ms. |
| ui_back.wav | 0.150 | 0.150 | no | 1 | -6.0 | -12.9 | -12.9 | 505 | 725 | 0% | 0.5% | 0.00% | - | ok | Two 50% pulse blips G4 then C4 (falling, lower), 150 ms. |
| countdown_beep.wav | 0.200 | 0.200 | no | 1 | -9.0 | -12.2 | -10.8 | 1152 | 1046 | 0% | 2.3% | 0.04% | - | ok | 200 ms G5 50% pulse beep with a flat top and a 4 ms attack. |
| countdown_go.wav | 0.500 | 0.500 | no | 1 | -1.0 | -13.4 | -14.3 | 987 | 2090 | 33% | 2.2% | 0.00% | - | ok | 500 ms: fast arpeggio C5 E5 G5 (three 30 ms steps) settling into a decaying C6 with a 12.5% C5 under it and a C3 triangle. |
| detonate_ready.wav | 0.700 | 0.700 | no | 1 | -1.0 | -12.6 | -13.6 | 1496 | 1959 | 16% | 5.8% | 0.09% | - | ok | Three rising 25% pulse siren sweeps (700 to 1500 Hz in 60 Hz steps, 200 ms each, gated, open 65%) ending on a C6 + G6 ding. |
| pickup.wav | 0.300 | 0.300 | no | 1 | -1.0 | -14.7 | -15.7 | 1485 | 2558 | 0% | 4.0% | 0.00% | - | ok | Two 50% pulse blips E5 then C6 60 ms apart plus a 12.5% G6 tick. |
| engine_loop.wav | 1.000 | 1.000 | yes | 1 | -1.2 | -11.3 | -12.6 | 191 | 236 | 83% | 0.2% | 0.01% | seam 0.10, -14.1 LUFS | ok | Exactly periodic (1 s) chip buzz: 110 Hz 12.5% pulse with periodic FM wobble and alternating firing level, 165 Hz 25% pulse, 55 Hz triangle, gated noise chuff; band-limited. |
| boost.wav | 0.800 | 0.800 | no | 1 | -3.0 | -10.3 | -10.3 | 1432 | 1070 | 6% | 2.5% | 0.10% | - | ok | Nitro surge: two detuned 25% pulses sliding 180 to 1100 Hz in 60 Hz steps, noise channel with a rising clock, triangle thump; 800 ms. |
| slowmo_in.wav | 0.600 | 0.600 | no | 1 | -1.0 | -14.3 | -15.3 | 739 | 978 | 25% | 1.4% | 0.03% | - | ok | Falling 50% pulse slide 900 to 70 Hz in 60 Hz steps, noise channel with a falling clock (9 kHz to 600 Hz), triangle sub thump; 600 ms. |
| slowmo_out.wav | 0.500 | 0.500 | no | 1 | -1.0 | -17.5 | -18.4 | 1191 | 1551 | 4% | 2.2% | 0.07% | - | ok | Rising 50% pulse slide 80 to 900 Hz in 60 Hz steps plus noise channel with a rising clock (600 Hz to 9 kHz), cubic swell then cut; 500 ms. |

## Open issues found by the analysis

- set b coin_cascade_loop: RMS +3.6 dB
