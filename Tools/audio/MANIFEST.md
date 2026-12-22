# TOTALLED audio manifest

All files 48 kHz, 16-bit PCM. Regenerate: `python Tools/audio/build_audio.py` (add `--music` for the ComfyUI music loops).
Synthesised sounds are seeded from the file name, so rebuilds are bit-identical.

Seam ratio = |last sample - first sample| divided by the RMS sample-to-sample step. A value near 1 or below means the wrap point is no bigger than a normal sample step (no click). 
Loops are loudness-matched to -14 LUFS (ffmpeg ebur128, integrated) with a memoryless soft limiter holding peaks under -1 dBFS (which preserves periodicity). One-shots are peak-normalised to -1 dBFS.

| File | Dur (s) | Loop | Ch | Peak dBFS | RMS dBFS | Centroid Hz | <200 Hz | Seam / LUFS | Spectral check | How it was made |
|---|---|---|---|---|---|---|---|---|---|---|
| bonus_big.wav | 1.20 | no | 2 | -1.0 | -14.4 | 1859 | 0% | - | - | Six-note brass fanfare C5 E5 G5 C6 E6 G6 into a held C major chord with bells, shimmer and reverb. |
| bonus_small.wav | 0.40 | no | 1 | -1.0 | -14.8 | 2107 | 0% | - | - | Three-note C6-E6-G6 rise: bell with triangle body, staccato then a held top note. |
| boost.wav | 0.80 | no | 1 | -3.0 | -10.3 | 1070 | 26% | - | - | Nitro surge: ignition thump, 180 to 1100 Hz saw turbine rising, band noise sweeping 400 Hz to 5 kHz, sub rumble; 800 ms. |
| brick_crumble_1.wav | 1.20 | no | 1 | -1.0 | -15.9 | 631 | 14% | - | - | Masonry collapse: crack, 650 Hz low-passed rumble (0.42 s decay), ~95 pitched thuds with falling density, dust hiss; 1.2 s. |
| brick_crumble_2.wav | 1.20 | no | 1 | -1.0 | -16.4 | 592 | 11% | - | - | Second seed of the masonry collapse. |
| coin_cascade_loop.wav | 1.50 | yes | 1 | -1.3 | -17.6 | 6996 | 0% | seam 0.29, -14.0 LUFS | pass | Circular placement of 135 random modal coin tinks (3-6.5 kHz) plus a faint pile-clatter bed: 1.5 s seamless loop. |
| countdown_beep.wav | 0.20 | no | 1 | -9.0 | -10.8 | 1046 | 0% | - | - | 200 ms G5 odd-harmonic beep with flat top. |
| countdown_go.wav | 0.50 | no | 1 | -1.0 | -14.3 | 2090 | 0% | - | - | 500 ms C6/E6/G6 brass-ish chord with octave bell, higher and longer than the beep. |
| crowd_panic.wav | 1.50 | no | 1 | -3.0 | -12.7 | 1155 | 0% | - | - | Seven overlapping synthesised voices: glottal saw stacks with rising/falling f0 (330-1000 Hz), vibrato, vowel formant banks (a/e/o) and breath noise; 1.5 s. |
| debris_rattle_1.wav | 0.80 | no | 1 | -1.0 | -22.2 | 3328 | 0% | - | - | 230 randomly clustered mini-resonators (blocks, 500-5200 Hz, 2-14 ms decay) with decaying density; 800 ms. |
| debris_rattle_2.wav | 0.80 | no | 1 | -1.0 | -21.0 | 3220 | 0% | - | - | Second seed of the block clatter with different clusters; 800 ms. |
| detonate_ready.wav | 0.70 | no | 1 | -1.0 | -13.6 | 1959 | 0% | - | - | Three rising self-FM alarm sweeps (700 to 1500 Hz, 233 ms each) that end on a C7 ding. |
| detonation.wav | 4.60 | no | 2 | -1.0 | -13.6 | 821 | 70% | - | pass | Player detonation, stereo 4.6 s: N-wave crack + 30 ms bright burst, 112-50 Hz saturated punch, 58-27 Hz sub, 65-320 Hz noise body, pink-noise fireball roar with low-pass sweeping 5 kHz to 340 Hz and turbulent AM, building slapback echoes, swelling L/R rumble to 4 s, 32 panned metal, glass and thud debris hits (0.3-3 s), street reverb, look-ahead limiter. |
| engine_loop.wav | 1.00 | yes | 1 | -8.8 | -12.6 | 236 | 66% | seam 2.58, -14.0 LUFS | - | Exactly periodic (1 s) additive engine: 110 Hz firing stack + 55 Hz half-order, exhaust chuff noise, integer-rate irregularity; saturated. |
| explosion_1.wav | 1.50 | no | 1 | -1.0 | -15.2 | 71 | 98% | - | pass | Fireball: 78-30 Hz sub sweep, 95-185 Hz thump, low-pass noise sweeping 7 kHz to 120 Hz, crack transient, crackle tail; 1.5 s. |
| explosion_2.wav | 1.50 | no | 1 | -1.0 | -15.3 | 61 | 99% | - | pass | Second explosion seed with different noise and debris. |
| explosion_big.wav | 2.50 | no | 1 | -1.0 | -12.9 | 55 | 99% | - | pass | Tanker blast: 68-22 Hz sub with ~1 s decay, longer noise sweep, heavy saturation and debris tail; 2.5 s. |
| fail.wav | 1.50 | no | 1 | -1.0 | -11.2 | 873 | 0% | - | - | Comic trombone: sawtooth stack at E4-Eb4-D4 then a sagging Db4 with vibrato, swept resonant wah filter on each note. |
| fire_loop.wav | 2.00 | yes | 1 | -1.0 | -13.7 | 609 | 53% | seam 0.34, -14.1 LUFS | - | Periodic 2 s fire: low-passed flame roar with slow noise modulation, 48 circularly placed crackle pops, faint hiss. |
| glass_smash_1.wav | 0.70 | no | 1 | -1.0 | -19.0 | 9116 | 0% | - | pass | High-passed crack transient, 110 ms shatter hiss and ~100 random modal glass tinkles (2.5-9.5 kHz) with decaying density. |
| glass_smash_2.wav | 0.80 | no | 1 | -1.0 | -18.8 | 7151 | 0% | - | pass | High-passed crack transient, 110 ms shatter hiss and ~100 random modal glass tinkles (2.5-9.5 kHz) with decaying density. |
| glass_smash_3.wav | 0.65 | no | 1 | -1.0 | -17.4 | 7761 | 0% | - | pass | High-passed crack transient, 110 ms shatter hiss and ~100 random modal glass tinkles (2.5-9.5 kHz) with decaying density. |
| horn_bus.wav | 0.80 | no | 1 | -4.0 | -9.2 | 480 | 2% | - | - | Buzzy mid-low bus horn: F3 + C4 with high FM index; 800 ms. |
| horn_car_a.wav | 0.60 | no | 1 | -4.0 | -10.4 | 942 | 0% | - | - | Two-voice self-FM horn (G4 + C5) with detuned pairs, soft-clipped and band-limited to a small speaker; 600 ms. |
| horn_car_b.wav | 0.55 | no | 1 | -4.0 | -11.9 | 861 | 0% | - | - | Higher two-note double honk (F4 + A4), 2 x 220 ms. |
| horn_truck.wav | 1.10 | no | 1 | -4.0 | -11.0 | 345 | 7% | - | - | Deep air horn: C3 + G3 + C4 self-FM stack with breath noise and slow attack; 1.1 s. |
| impact_heavy_1.wav | 1.00 | no | 1 | -1.0 | -14.2 | 1550 | 56% | - | pass | Heavy wreck hit: 110-45 Hz sweep with 0.3 s sub body, transient, ~200-event crunch, ring, rumble tail; saturated. |
| impact_heavy_2.wav | 1.00 | no | 1 | -1.0 | -15.8 | 1388 | 64% | - | pass | Heavy wreck hit: 110-45 Hz sweep with 0.3 s sub body, transient, ~200-event crunch, ring, rumble tail; saturated. |
| impact_heavy_3.wav | 1.00 | no | 1 | -1.0 | -14.4 | 1216 | 67% | - | pass | Heavy wreck hit: 110-45 Hz sweep with 0.3 s sub body, transient, ~200-event crunch, ring, rumble tail; saturated. |
| impact_medium_1.wav | 0.60 | no | 1 | -1.0 | -16.4 | 1234 | 69% | - | pass | Medium crunch: 180-85 Hz sweep body, transient, ~120-event crunch cluster, ring, light rumble; saturated. |
| impact_medium_2.wav | 0.60 | no | 1 | -1.0 | -15.0 | 3210 | 51% | - | pass | Medium crunch: 180-85 Hz sweep body, transient, ~120-event crunch cluster, ring, light rumble; saturated. |
| impact_medium_3.wav | 0.60 | no | 1 | -1.0 | -14.2 | 2703 | 53% | - | pass | Medium crunch: 180-85 Hz sweep body, transient, ~120-event crunch cluster, ring, light rumble; saturated. |
| impact_small_1.wav | 0.30 | no | 1 | -1.0 | -17.4 | 4093 | 21% | - | pass | Light hit: 250-120 Hz thump, broadband noise transient, 40-event crunch cluster, short metal ring; saturated. |
| impact_small_2.wav | 0.30 | no | 1 | -1.0 | -17.2 | 4556 | 26% | - | pass | Light hit: 250-120 Hz thump, broadband noise transient, 40-event crunch cluster, short metal ring; saturated. |
| impact_small_3.wav | 0.30 | no | 1 | -1.0 | -16.4 | 5643 | 19% | - | pass | Light hit: 250-120 Hz thump, broadband noise transient, 40-event crunch cluster, short metal ring; saturated. |
| jackpot.wav | 4.00 | no | 2 | -1.0 | -16.5 | 1004 | 31% | - | - | Full payout: 12-note bell run, 3 s coin-tink cascade, G-G-G-C brass fanfare, bell crash, bass root, reverb. |
| medal_bronze.wav | 1.00 | no | 2 | -1.0 | -16.3 | 701 | 0% | - | - | Brass pickup G4 then C major triad (C4 E4 G4) with a bell; dry-ish, modest. |
| medal_gold.wav | 2.00 | no | 2 | -1.0 | -17.6 | 1500 | 0% | - | - | Four-note brass ascent C5 E5 G5 C6 then wide chord, bells, cymbal shimmer. |
| medal_platinum.wav | 2.50 | no | 2 | -1.0 | -16.2 | 1435 | 17% | - | - | Seven-note brass climb, huge chord with pad, sub root, bright bells and long shimmer. |
| medal_silver.wav | 1.50 | no | 2 | -1.0 | -16.7 | 978 | 0% | - | - | Brass run C5-E5-G5 into a C-E-G-C chord, double bell, light shimmer. |
| metal_scrape_loop.wav | 1.00 | yes | 1 | -11.4 | -16.8 | 4442 | 0% | seam 0.87, -14.0 LUFS | - | Periodic 1 s scrape: inharmonic integer-Hz partials, rough AM at 37 and 53 Hz, slow stick-slip amplitude noise. |
| multiplier_up.wav | 0.60 | no | 1 | -1.0 | -15.8 | 2008 | 0% | - | - | Exponential sine glissando 500 to 2093 Hz in 0.38 s landing on a C7 coin ding. |
| music_menu_loop.wav | 30.97 | yes | 2 | -1.0 | -17.6 | 1931 | 56% | seam 0.09, -14.0 LUFS | - | ACE-Step 1.5 turbo (ComfyUI), requested 124 BPM E minor, instrumental, hard revamp prompt; best of 5 seeds by measurement (seed 505). Measured tempo 124.0 BPM; 16-bar bar-aligned window taken from 42.1 s with the 3 s tail cross-faded into the head (equal power). |
| music_run_loop.wav | 44.65 | yes | 2 | -1.3 | -18.0 | 2902 | 53% | seam 0.09, -14.0 LUFS | - | ACE-Step 1.5 turbo (ComfyUI), requested 174 BPM F minor, instrumental, hard revamp prompt; best of 5 seeds by measurement (seed 202). Measured tempo 172.0 BPM; 32-bar bar-aligned window taken from 32.4 s with the 3 s tail cross-faded into the head (equal power). |
| music_tally_loop.wav | 30.00 | yes | 2 | -1.0 | -16.7 | 1198 | 71% | seam 0.01, -14.0 LUFS | - | ACE-Step 1.5 turbo (ComfyUI), requested 128 BPM D minor, instrumental, hard revamp prompt; best of 5 seeds by measurement (seed 505). Measured tempo 128.0 BPM; 16-bar bar-aligned window taken from 44.1 s with the 3 s tail cross-faded into the head (equal power). |
| new_best.wav | 1.50 | no | 2 | -1.0 | -17.1 | 3762 | 0% | - | - | Rising C-major-pentatonic bell sparkle run (11 notes, 45 ms apart) ending in a C7/E7/G7 ring with glass shimmer. |
| pickup.wav | 0.30 | no | 1 | -1.0 | -15.7 | 2558 | 0% | - | - | Bright collect: E6 then C7 coin-bells 60 ms apart plus a sparkle of high tinks. |
| reel_spin_loop.wav | 1.00 | yes | 1 | -1.2 | -15.2 | 1531 | 9% | seam 0.21, -14.0 LUFS | - | Periodic 1 s loop (all components have integer cycles per second): band noise whirr, 120 Hz motor stack, 16 soft ticks. |
| reel_stop.wav | 0.30 | no | 1 | -1.0 | -15.3 | 1167 | 6% | - | - | Mechanical clunk (pitch-dropping thump + noise click) followed by a C6 bell ding. |
| skid_loop.wav | 1.00 | yes | 1 | -12.6 | -16.2 | 2223 | 3% | seam 0.65, -14.0 LUFS | - | Periodic 1 s tyre squeal: 14 integer-Hz sines (1.5-2.6 kHz) with integer-rate FM, formant-shaped noise, rubber grumble. |
| slowmo_in.wav | 0.60 | no | 1 | -1.0 | -15.3 | 978 | 29% | - | - | Pitch-dropping whoosh: band noise sweeping 6 kHz to 200 Hz plus a 900-70 Hz sine sweep and a sub thump; 600 ms. |
| slowmo_out.wav | 0.50 | no | 1 | -1.0 | -18.5 | 1551 | 7% | - | - | Rising whoosh: band noise sweeping 200 Hz to 6 kHz plus an 80-900 Hz sine sweep, quick cut at the peak; 500 ms. |
| tally_coin.wav | 0.25 | no | 1 | -1.0 | -18.5 | 2427 | 0% | - | pass | Modal coin ding: inharmonic partials 1, 2.32, 4.25, 6.63, 9.38 on C7 plus a high noise tink. |
| tally_item.wav | 0.50 | no | 1 | -1.0 | -15.7 | 1742 | 0% | - | pass | Kerching: drawer clunk plus ratchet clicks, then a C6/G6/E7 bell chord with coin tinks. |
| tally_item_big.wav | 0.90 | no | 1 | -1.0 | -15.4 | 2700 | 0% | - | pass | Bigger kerching: clunk, then C6-E6-G6-C7-E7 bell arpeggio with held C chord and coin sprinkle. |
| tally_tick.wav | 0.04 | no | 1 | -1.0 | -13.3 | 1258 | 0% | - | pass | Bright two-partial blip (C6 + octave) with a 1 ms noise click and fast exponential decay. |
| ui_back.wav | 0.15 | no | 1 | -6.0 | -12.9 | 725 | 0% | - | - | Two soft-square blips G5 then C5, descending, 150 ms. |
| ui_move.wav | 0.06 | no | 1 | -1.0 | -13.4 | 1369 | 0% | - | - | 60 ms soft E6 sine tick with 1 ms attack. |
| ui_select.wav | 0.15 | no | 1 | -6.0 | -12.5 | 1863 | 0% | - | - | Two soft-square blips C6 then G6, 150 ms. |
| whoosh_pass.wav | 0.40 | no | 1 | -1.0 | -17.3 | 3679 | 1% | - | - | Close vehicle pass: Gaussian-gated band noise whose centre rises then falls, plus a Doppler engine tone gliding 300 to 190 Hz; 400 ms. |
