# X — Visual Concept Selection (Phase 2 gate)

> **Decision needed from you.** Pick one direction, combine elements (e.g. "B's chassis with A's hero"), or ask for changes. Nothing below is implemented as a real UI. These are Blender renders plus a simulated native layer.

## What you're looking at

| File (per concept folder) | Purpose |
|---|---|
| `X_<concept>_neutral.png` | Even, practical lighting. **Judge legibility with this one** |
| `X_<concept>_dramatic.png` | Atmosphere and material character |
| `X_<concept>_annotated.png` | Cyan = interactive native control · green dashed = live audio-driven display · unmarked = decorative Blender bitmap |
| `<concept>.blend` | Editable Blender 5.3 scene (named collections: Camera, Chassis, PresetBrowser, Hero, Controls, Lighting) |
| `layout.json` | The native-layer spec (every text, control and region in plugin pixels) |
| `../X_concepts_contact_sheet.png` | All three side by side |

- **Size:** every render is **1600 × 1000 at 100 % plugin scale**. What you see is the real pixel size of text and controls, not a zoomed beauty shot.
- **Camera:** all three share one orthographic camera and one pixel grid (`lib/xui.py`).
- **Content:** all three show the same example state: preset *Drop Point* (808) selected, note A1 / 55 Hz, WEIGHT 72 %, BITE 38 %, MOTION 55 %, OUTPUT −3 dB, category ALL.
- **Rendering split:** Blender renders the physical form and light. Text, value arcs, traces, LEDs and icons are drawn by `compose.py` in Inter and JetBrains Mono (SIL OFL). This mirrors the runtime plan: Blender bitmap layers underneath native, scalable JUCE controls and text.
- **Hero images are representative stills.** How each one animates from real audio is described under its concept below.

Every concept shares the same control hierarchy:
- left preset browser with search, category filter, favourites, selected state, prev/next and save
- a central hero visual with a note/Hz readout and a small scope + spectrum
- **three macros** (WEIGHT / BITE / MOTION) plus OUTPUT
- quality/voice status
- five detail sections (Source · Sub · Shape · Move · Drive) that open a secondary view

---

## A — MONOLITH  (sculpted mass / sonic object)

**Identity:** warm cast graphite, one obsidian mass, amber light. Quiet and heavy, and nothing competes with the object. X reads as *a weight you hold*.

**Hero — "Mass & Orbits" (live mapping):**

| Visual property | Driven by (analysis contract, ARCHITECTURE §6) |
|---|---|
| Mass volume / swell | sub-band RMS (< 120 Hz), smoothed ~80 ms |
| Surface grain amplitude | upper-band RMS (harmonic energy) |
| Amber halo brightness | fundamental level (note known exactly from the voice manager) |
| Orbit rings 2–5 brightness | energy in bands centred on harmonics 2·f0…5·f0 (FFT on the UI thread) |
| Short squash on attack | amp-envelope derivative |
| Slow drift / rotation | MOTION macro × LFO phase |
| Settles | all of the above decay to rest when voices = 0 |

**Implementation:** the mass is a stack of pre-rendered Blender frames (a normal map + a few lit "swell" states). It's blended in JUCE software rendering, with halo and orbits as native vector strokes. It doesn't need a GPU. An optional GPU version later could deform a real mesh.

- **Strengths:** the strongest single identity. Very simple surface. The hero is the most "object-like" and premium. The dark palette suits late-night DAW use.
- **Risks:** a large hero leaves less room for diagnostic detail (the scope and spectrum are small). Amber on graphite needs careful contrast work for small text (faint category tags are borderline, see the neutral render). The obsidian look relies on good highlights, and bitmap frames must not look canned.

**Tokens:**
- Graphite slab `#17140F`, floor `#0D0B09`, amber `#FF9A3C`, ember `#FF5200`, bone text `#ECE4D6`, muted `#8C8478`
- Radii 18 px (panels), 12–17 px (pills), round wells
- Light: soft top-left key, cool rim
- Type: Inter Display Semibold numerals; Inter Semibold caps, tracked +2 px

---

## B — INSTRUMENT  (precision instrument / machined hardware)

**Identity:** bead-blasted titanium with black-glass displays milled into it, knurled aluminium knobs with engraved scales, and signal-orange as the only accent. X reads as *a measuring instrument for low end*. Most "pro tool", least decorative.

**Hero — "Spectral Terrain" (live mapping):** a ridgeline history of the output spectrum. Log frequency runs left→right (20 Hz–6 kHz), time runs back→front (newest row in front, ~30 rows ≈ 1 s), and height is level.
- The sub region (< 120 Hz) is lit orange and harmonics warm white. You *see* the sub hold steady while BITE grows the harmonic ridges.
- The 808 pitch drop is visible as the fundamental ridge sliding left on the attack (shown in the still).
- Rows are only lit where there is energy, so silent bands sit dark.

**Implementation:** a FFT on the UI thread from the decimated sample FIFO, drawn as native paths with occlusion fills. It's cheap in software (30 polylines × ~200 points). Blender supplies the chassis, glass, knob and button layers. The knob pointer is a rotated sprite.

- **Strengths:** the most *informative* hero; it teaches what the engine does. Classic hardware affordances (knobs, push-buttons, LED meters) are instantly understood. It has the highest information density and still stays orderly. The readout windows under each knob give exact values.
- **Risks:** the hardware look is the most familiar visual genre, so it's the closest to "premium plugin" convention. A light titanium chassis next to black displays makes a high-contrast frame that some users find tiring. Engraved dark labels on mid-grey metal need checking at 100 % (the neutral render shows they hold). Large rotary knobs are slower to fine-tune than faders.

**Tokens:**
- Titanium `#7E848A`, engraving `#1E2125`, black glass `#07080A`, signal orange `#FF5A1F`, backlit text `#EFE9DD`, dim `#7C838C`
- Radii 10–12 px (milled corners), 7 px readouts
- Light: soft overhead (neutral) / grazing left key (dramatic)
- Type: Inter Bold caps, tracked +2.6 px, for engraving; JetBrains Mono for values

---

## C — FIELD  (organic field / resonant matter)

**Identity:** pale porcelain, soft radii, a pool of black ink set into the body, and ultramarine as the only accent. A light theme, and the least like a typical plugin. X reads as *a calm, physical surface that the bass disturbs*.

**Hero — "Resonant Membrane" (live mapping):** the ink surface is modelled as a circular membrane using its real vibration modes (Bessel functions, rendered analytically here).

| Mode | Driven by |
|---|---|
| (0,1) central swell | fundamental / sub RMS |
| (0,2) ring | 2nd-harmonic energy |
| angular lobes (3θ, 5θ) | upper-harmonic bands |
| fine ripple | transient detector |

MOTION modulates the phase so the surface breathes. With no note, the membrane relaxes flat. This is the most *physically honest* metaphor of the three: low frequencies literally make the big shape, high frequencies the fine detail.

**Implementation:** a height-field (~96×96) computed on the UI thread from mode amplitudes. It's shaded with a pre-rendered stripe-reflection environment from Blender (normal → lookup), which is affordable in software at 30 fps. A GPU version could run it at full resolution.

- **Strengths:** the most distinctive and least derivative. Vertical faders are fast and exact. The right card **shows the active macro's mapping** ("WEIGHT → Sub level −6 → +3 dB…"), which meets the "no hidden macro behaviour" requirement head-on. It's very legible: dark ink text on porcelain.
- **Risks:**
  - A light UI is unusual in DAWs and can glare in dark studios. A dark "ink" variant would be needed, which roughly doubles the UI asset work.
  - The membrane needs the most rendering work of the three to look right live.
  - Soft, low-contrast secondary text (preset descriptors) gets weak under dramatic light.
  - The porcelain look can read as "consumer app" if the details aren't kept sharp.

**Tokens:**
- Porcelain `#E6E1D7`, card `#F3F0EA`, ink `#161822`, muted ink `#646672`, faint `#9B968D`, ultramarine `#2E3BF0`
- Radii 30 px (cards), 13–20 px (pills/slots)
- Light: overcast (neutral) / low warm sun + cool sky (dramatic)
- Type: Inter Display Light numerals, Inter Medium/Semibold sentence case

---

## Comparison (my assessment — you decide)

Scored 1–5 against the dossier §19.2 criteria. Subjective, based on the renders.

| Criterion | A Monolith | B Instrument | C Field |
|---|---|---|---|
| Distinctiveness | 4 | 3 | 5 |
| Simplicity | 5 | 3 | 4 |
| Legibility at 100 % | 3 | 4 | 5 |
| Preset-browser clarity | 4 | 4 | 5 |
| Hero prominence | 5 | 4 | 5 |
| Hero *informativeness* | 3 | 5 | 4 |
| Control affordance | 4 | 5 | 4 |
| Native-UI feasibility / stability risk | 5 (lowest risk) | 5 | 3 |
| Asset weight | low | medium | medium–high (needs a dark variant) |
| Ageing as a premium product | 4 | 3 | 4 |

**My recommendation:** **A's object-led calm with B's spectral terrain as the secondary "analyse" view.** That keeps one signature hero, adds a diagnostic view one click away, and stays on the lowest-risk rendering path. If you want the most original product, choose **C**, but be aware that it commits us to designing a dark variant as well.

## Reproduce

```bash
python -m venv .venv && .venv/bin/pip install bpy==5.3.0 pillow numpy
.venv/bin/python design/concepts/concept_a_monolith.py   # add --preview for a fast 40 % draft
.venv/bin/python design/concepts/concept_b_instrument.py
.venv/bin/python design/concepts/concept_c_field.py
.venv/bin/python design/concepts/compose.py
```
