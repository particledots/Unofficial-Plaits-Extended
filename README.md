# Weaves Extended

(Version 0.3.0, 2 Dec 2026: restyled and renamed; it was "Unofficial Plaits Extended". Same plug-in underneath, so old projects open in it.)

A community AU / VST3 instrument for Logic Pro (and other hosts) that plays the Plaits macro-oscillator engines **plus the
extra models from Rubato Audio's Plaits Palette** and the community models in it. 95 models in one plug-in.

This is not a Mutable Instruments, Emilie Gillet or Rubato Audio product, and none of them support it.

Same approach as the other plugins in this series (Thirty Heads / Wrongs / Plaits / Chladni, formerly Unofficial Beads / Rings / Plaits / Elements): the DSP is the original open-source
code, wrapped with JUCE, built on GitHub Actions so nothing has to be compiled locally.

## What is in it

- 61 Mutable Instruments models: the stock Plaits models (including the three 6-Op FM banks) and the other Mutable-authored models in the Palette (Braids-style oscillators, extra percussion and physical models).
- 21 Rubato Lab models and 13 community models (Tom Burns, Dylan Bolink, Combust, Tim Churches, Dirk Hoppmann).
- **Macro 4**: the Palette's fourth synthesis control. 0.5 is neutral; stock Plaits models ignore it.
- Each knob shows what the selected model calls it.

Left out on purpose (`EXCLUDED` in `tools/gen_models.py`): the two retired Virtual Analog variants, and **Natural Speech**, whose
bundled demo data is encoded from TTS-generated audio with no stated data licence.

## Getting the plug-in

1. Open the **Actions** tab, pick the latest passing run, download the **Plaits-Extended-macOS** artifact.
2. Follow `INSTALL.txt` inside it.

## The panel (0.3.0)

Black panel with gold hairline frames: Model, Sound (named by the model), Pitch, Decay and Low-pass gate, Envelope. Cosmetic change only: all 15 controls keep their names, order, ranges and defaults; plug-in codes are unchanged (aumu PlEx Ptdt); projects saved by 0.2.0 load as saved. New: a Zoom menu (75-200%, stored with the project; old projects open at 100%).

Confirmed by the owner in Logic on 2 Dec 2026 ("everything works and looks good"; which Mac was not named, the Intel Mac list was asked for; M4 not reported separately). Checked in CI (`WeavesCheck`, 978 checks): control list identical to 0.2.0, saved projects load, title and every text fit in the drawn pixels at 75/100/150/200% for all 95 models, and the 30-times-a-second update is lighter than redrawing the whole panel (0.3 ms against 1.9 ms at 100%). The macOS build checks the AU identity. Panel pictures are on the `panel-pictures` branch.

If Logic still shows the old name: Plug-in Manager, Reset & Rescan Selection, then restart Logic. Delete the old "Unofficial Plaits Extended" .vst3 by hand; the installer removes the old .component.

## What has and has not been verified

(Rows below are from 0.2.0 unless dated.)

Confirmed by the GitHub macOS build (Actions run for commit `46d3d1e`) and, for the tests, also on Linux with both g++ and clang.

| Check | Status |
|---|---|
| All 118 DSP files compile, 95 models register, AU + VST3 build, ad-hoc sign, package | passes in macOS CI |
| Every model x 3 envelope modes x 3 sample rates: finite, bounded, not silent; pitch within 5 cents (`engine_test`, 1440 runs) | passes in macOS CI |
| Switching models while notes play, with junk-filled memory (`sweep_test`) | passes in macOS CI |
| Every engine fits the shared RAM block (`ram_probe`; largest need 16 KB of 32 KB) | passes in macOS CI |
| All models through the real plug-in code: menu index <-> model name, MIDI -> sound, Macro 4, state save/restore (`plugin_test`) | passes in macOS CI |
| Pitch Snap (Off / Steps / Semitones on Transpose + Fine Tune, 0.2.0): the snapping function is exact, the pitch lands on the snapped note (measured), every model stays finite in all three modes (`pitch_snap_test`); the real parameters give the same pitch and a project saved without it loads with it Off (`plugin_test`) | passes in macOS CI |
| Pitch Snap Off sounds exactly like 0.1.0: 130 million samples (every model x 3 envelope modes x 5 Transpose values x 2 sample rates) from the 0.1.0 engine and the new engine compared byte for byte | identical, checked once on Linux (g++), not part of CI |
| Pitch Snap in Logic: menu, Transpose readout, sound | confirmed by the owner on both Macs (23 Oct 2026): works |
| Download is universal (arm64 + x86_64), minimum macOS 11 | built with those settings; **not independently confirmed** (the `lipo` lines are in the CI log of the "Package" step) |
| Loads in Logic on the M4 Mac mini | confirmed by the owner ("works and sounds fabulous"; all plug-ins confirmed on both Macs, 23 Oct 2026) |
| Loads on the Intel Mac (macOS 12.7) | confirmed by the owner (23 Oct 2026) |
| MIDI gate / velocity feel right in a real session | plays from MIDI in Logic (owner); gate and velocity feel not specifically reported |
| Sounds like the Palette hardware | **not checked: needs listening** |

Tolerances worth knowing: the tests' peak limit is 2.0 (the module clips to 1.0, but resampling a hot, clipped waveform overshoots, and
the overshoot differs slightly between compilers); in the knob-extreme stress run a model may be quiet (e.g. Question Mark with all
three main knobs at 0) as long as it stays finite.

Known behaviour: Kick, Skins, Circuit Zaps and Metalwork only sound when triggered, so they are silent in the Drone envelope mode
(the engines have no free-running mode).

## Layout

- `src/` plug-in code (JUCE), the JUCE-free engine wrapper, headless tests
- `third_party/` vendored DSP; `third_party/PALETTE_VERSION` records the exact source commits
- `tools/vendor_palette.sh` re-copies the DSP (and applies the two small patches that lift the firmware's 32-engine limit)
- `tools/gen_models.py` regenerates the model list, engine config, source list and credits from the Palette catalog
- `check/` the panel check program (`WeavesCheck`) and its golden files from 0.2.0; `fonts/` Space Grotesk and Marcellus (OFL)
- `licenses/` credits and licence text (also shipped in the download)

## Licence

MIT throughout, see `licenses/`. Every author keeps their copyright; the credits are in `licenses/CREDITS.md` and the plug-in's ABOUT button.
