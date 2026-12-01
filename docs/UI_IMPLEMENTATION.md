# PROJECT X editor — implementation notes (Phase 6)

**Status:** implemented. Tested headlessly: Xvfb snapshots, plus an editor/audio soak under ASan/UBSan. Results are in TEST_RESULTS.md. **Not yet tested in FL Studio.**

## Rendering model
- **Chassis:** a Blender render (`Resources/UI/bg_up.jpg`, 3200×2000 = 2× the 1600×1000 layout).
  - It contains **no live or state-dependent elements**: no membrane, reticle, knob pointers, selected row or text.
  - The editor rescales it once to the window's physical pixel size and caches it, so per-frame repaints are plain blits.
- **Pressed states:** `bg_down.jpg` is the same scene with every section key and category chip pressed, lamps lit.
  - At load, the editor crops just the key and chip regions out of it and then releases the full image.
  - The active key or chip is drawn from those crops, so pressed states are real Blender renders, not imitations.
- **Native JUCE (scales, updates, never baked):** all text, knob pointers, value arcs and printed scales, counters, the preset list, search, selectors, the membrane, scope, spectrum, meters, mapping sheet and detail pages.
- **Software rendering only. No OpenGL** (D-007), so there is no graphics-context lifetime risk, which was the IH1 concern.

## Blender object → UI component map (`design/concepts/concept_d_project_x.py`, `--ui=up|down`)
| Blender object(s) | Editor component |
|---|---|
| `Browser_SteelFrame`, `Browser_Paper`, `Browser_SearchSlot` | `ui::PresetBrowser`: search `TextEditor` sits on the black slot |
| `Chip_*` (cream up / red down) | category chips in `PresetBrowser`; the active chip is a `bg_down` crop |
| `Brand_X` | X mark; a click opens the About card |
| `Readout_Steel` | readout strip: preset name, category tag, NOTE counter, VOICE/QUALITY `KeySelector`s |
| `Porthole_Bezel`, `Bezel_Screw_*`, `Cabinet_Underfloor` | `ui::MembraneView` sits inside the bezel; the reticle is drawn natively |
| `Cabinet_XEngrave_*` | static brand X grooves (bitmap) |
| `Scope_Frame_*`, `Scope_Glass_*` | `ui::ScopeView`, `ui::SpectrumView` (opaque, inside the glass) |
| `Section_*` + `Section_*_Lamp` (up/down) | section keys; the active key is a `bg_down` crop; a click opens `ui::DetailPanel` |
| `Macro_*_Bakelite`, `Macro_*_AluCap`, `KnobWell_*` | `ui::MacroKnob` (transparent slider: pointer, scale, red arc) |
| `Global_Output_*` | output `MacroKnob` + counter + L/R meters |
| `Mapping_Paper` | macro-mapping sheet (native text) + RESET MACRO |

## Live data path
Audio thread → `AnalysisTap` (Source/Plugin/AnalysisTap.h). It uses atomics only and does nothing while no editor is open.
- **Data:**
  - a mono sample ring of 16k atomics
  - sub, low-mid and high band envelopes plus a transient value
  - peaks, note and voice count
- **Consumer:** one 30 Hz editor timer advances the membrane, scope (triggered on the played note's period), spectrum (4096-point FFT on the UI thread), meters and NOTE counter.

**Membrane mapping:** height = Σ mode amplitude × precomputed circular-membrane modes (Bessel J0, J3, J5, J7, plus a ripple).

| Measured feature | Membrane mode |
|---|---|
| sub envelope | central swell |
| low-mid envelope | ring |
| high envelope | 3- and 5-lobe modes |
| transient | ripple |
| MOTION | rotation and the 7-lobe mode |

It is shaded by reflecting studio stripes off the surface normals. It relaxes to an idle breath when silent.

## Lifetime rules (KNOWN_RISKS R-01)
1. The editor destructor runs: `stopTimer()` → `tap.editorOpen = false` → children destroyed (attachments before sliders).
2. Deferred callbacks (detail-panel close, About, save dialog) hold `SafePointer`s.
3. Shared assets (`SharedResourcePointer<ui::Assets>`) are immutable after construction and freed with the last editor. There is no `thread_local` and no static GUI objects.
4. UI-only state (favourites) lives in `X.settings` (JUCE `PropertiesFile`), never in plugin state.

## Size
- The layout is 1600×1000 and scales uniformly at a fixed 16:10 aspect ratio.
- Default window is 1280×800; resizable from 800×500 to 2400×1500.
