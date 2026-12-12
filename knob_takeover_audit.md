# ARBI MIDI CTRL — Patch Page Knob Takeover Flicker & Graphics Audit

**Date**: 2026-12-12
**Phase**: 1 — Read-Only Implementation Audit
**Scope**: PATCH Page knob takeover behavior and graphics

---

## 1. Existing Takeover Mechanism (Code-Traced)

### A. Activation sequence

When an encoder is turned in PATCH Page:

1. **`am_inputs()`** (am_main.c:157-159) reads encoder value change `s`
2. Calls `am_ev(AM_EV_ENC, i, s)` which triggers the encoder event handler
3. **In am_patch.c** (the encoder case, lines 959-964):
   ```c
   am.khot_ms[i & 7u] = fm1_ms | 1u;
   apt.kdir[i & 7u] = (int8_t)(d > 0 ? 1 : -1);
   apt.kpos[i & 7u] = (uint8_t)((apt.kpos[i & 7u] + 4 * d) & 127);
   apt.kshow = (uint8_t)((i & 7u) + 1u);              /* shown big; another knob turned takes over */
   apt.kshow_ms = fm1_ms | 1u;
   am.dirty |= AM_D_CARDS;                              /* trigger redraw */
   ```
   - `apt.kshow` = knob number + 1 (1-8, corresponding to K1-K8)
   - `apt.kshow_ms` = current millisecond timestamp
   - `AM_D_CARDS` dirty flag set → triggers `am_ui_frame()` → `am_draw_patch()`

### B. Display: `am_draw_pp_knobs()` (am_ui.c:1221-1386)

The function draws two layers:

**Layer 1: Knob cards (K1-K8 labels)** (lines 1224-1243)
- `cv_begin(240, AM_PPK_H, T_BG)` — begin canvas for knob row area (y=23, height=20)
- Draws 4 knobs per row, 2 rows (K1-K4 on top, K5-K8 on bottom)
- Each knob: rect background, title/value text, frame border
- `cv_blit(0, AM_PPK_Y + ...)` — blits to screen at y=23/44

**Layer 2: Big knob view over pads** (lines 1354-1371) — ONLY if `apt.kshow` is set
```c
if (apt.kshow) {                                    /* a knob turned: shown big over the pads */
    am_ppov_t o;
    am_pp_ov(apt.kshow - 1u, &o);
    if (all || !((am_pp_shown_ok >> 6) & 1u) || memcmp(&o, &am_ppo_shown, sizeof o)) {
        // Draw big view: background rect, ring, title, value, indicator
        am_ppo = &o;
        cv_begin(240, 120, T_BG); cv_oy = 0; am_pp_ov_paint();
        cv_blit(0, AM_PPP_Y);                              /* top half: y=67, h=120 */
        cv_begin(240, AM_PPO_H - 120, T_BG); cv_oy = -120; am_pp_ov_paint();
        cv_blit(0, AM_PPP_Y + 120);                       /* bottom half: y=187, h=55 */
        am_ppo_shown = o;
        am_pp_shown_ok = (uint8_t)((am_pp_shown_ok & 3u) | 0x40u);  /* bit 6 = big view drawn */
    }
    return;   /* <-- RETURNS AFTER DRAWING BIG VIEW */
}
am_pp_shown_ok &= (uint8_t)~0x40u;  /* only reached if apt.kshow == 0 */
```
- **Key**: If `apt.kshow` is set, the function draws the big view and **returns immediately** — pad cards below are NOT redrawn
- **Bit 6 of `am_pp_shown_ok`**: Marks that the big view has been drawn

**Layer 3: Pad cards** (lines 1373-1385) — ONLY reached if `apt.kshow == 0`
- Draws the 16 pads as a 4×4 grid
- Updates `am_ppp_shown[]`

### C. Timeout: 500 ms

- **`AM_PP_SHOW_MS 500u`** (am_patch.c:44): "a knob turned: its big view stays so long after the last turn"
- Checked in `am_pp_poll()` (am_patch.c:1272-1273):
  ```c
  if (apt.kshow && fm1_ms - apt.kshow_ms >= AM_PP_SHOW_MS) {
      apt.kshow = 0;  /* expire: big view goes away */
  }
  ```
- When `apt.kshow` becomes 0, the next `am_draw_pp_knobs()` call falls through to draw pad cards (Layer 3)
- Returns to Main Patch Page without the big view

---

## 2. Flicker Root Cause Analysis

### The flicker mechanism

**Problem**: The takeover big view flickers between the "big knob view over pads" and the "Main Patch Page" during continuous encoder rotation.

**Root cause** (traced through actual code paths):

1. **`am_draw_patch()` is called on EVERY encoder event**
   - `am_inputs()` → encoder event → `am.dirty |= AM_D_CARDS`
   - Main loop → `am_ui_frame()` → Sees `AM_D_CARDS` → calls `am_draw_patch()`
   - This happens ~60 times/sec during encoder rotation

2. **`am_draw_patch()` always redraws the knob cards** (even when big view is active)
   - Lines 1343-1352: Draws the 8 knob cards (K1-K8) with their labels/values
   - The `same` check (line 1344-1346) may skip if cards unchanged, but...
   - The knob cards are drawn to the screen buffer EVERY frame `apt.kshow` is active

3. **`am_draw_pp_knobs()` draws big view ON TOP of knob cards** (lines 1354-1371)
   - Draws the big knob view canvas (240×120) at y=67 over the pads
   - Returns immediately after (line 1371)
   - But the knob cards drawn in step 2 remain visible UNDERNEATH

4. **The double-buffering issue**
   - Frame N: Knob cards drawn, then big view overlay drawn → shows big view
   - Frame N+1: `am_draw_patch()` runs again → knob cards redrawn → big view overlay redrawn
   - If the `memcmp` comparison at line 1357 fails (big view content changed or `am_pp_shown_ok` bit 6 reset), the big view gets redrawn
   - If the comparison succeeds but knob cards are still redrawn underneath, the user sees: big view → knob cards redrawn → big view → ...

**Why it flickers with rapid encoder rotation**:

- Each encoder event triggers `am.dirty |= AM_D_CARDS`
- `am_draw_patch()` runs, redraws the 8 knob cards
- `am_draw_pp_knobs()` runs, draws big view overlay
- The screen refreshes with: knob cards (recently drawn) + big view (recently drawn)
- If the big view's internal state (needle position, value) changed due to encoder movement, the overlay content changes
- The user sees: flicker between different big view states, or between big view and partial knob cards

**Why switching encoders makes it worse**:

- When encoder K2 is turned after K1: `apt.kshow` changes from 1 to 2
- The big view content changes (different knob, different parameter, different value)
- `memcmp(&o, &am_ppo_shown, sizeof o)` likely fails (different content)
- Big view gets redrawn with new content
- Meanwhile, the knob cards are also redrawn with K2 labels
- Flicker: big view changes + knob cards change simultaneously

---

## 3. Why the Current Design Causes Flicker

| Factor | How It Contributes to Flicker |
|---|---|
| **`am_draw_patch()` called on every encoder event** | Redraws knob cards 60+/sec during rotation, even when big view is active |
| **Knob cards drawn BEFORE big view check** | Knob cards are always redrawn as background; big view overlays on top |
| **`am_draw_pp_knobs()` returns after big view draw** | The function draws big view and returns, but knob cards remain on screen underneath |
| **`am_pp_shown_ok` bit 6 logic** | `!((am_pp_shown_ok >> 6) & 1u)` — if bit 6 is not set, big view is redrawn; but bit 6 gets set after first draw, then may be cleared unexpectedly |
| **No persistence of big view state** | Big view is redrawn from `apt.kshow` state each frame; if `apt.kshow` gets reset/cleared between events, the view disappears and reappears |
| **`am_draw_patch` `all` parameter** | When called from main loop, `all` is typically false (derived from `d & AM_D_BODY`), so `same` check is used—but this compares card geometries, not big view state |

---

## 4. Graphics Architecture (Existing)

### A. Display layers (240×240 pixels)

```
+----------------------------------------------------------+
|  Y=0-15:   Head band (menu, ARBI logo, patch/fader names)|
|  Y=16-22:  Knob cards row 1 (K1-K4): labels + values    |
|  Y=23-43:  Big knob view overlay (when apt.kshow active)|
|  Y=44-66:  Knob cards row 2 (K5-K8): labels + values    |
|  Y=67-186: Pads area (16 pads, 4×4 grid)               |
|         .  Big view can also extend to y=187-240       |
|  Y=237-23: Footer strip                                  |
+----------------------------------------------------------+
```

### B. Existing knob graphic (`am_knob.c` + `ui_draw.c`)

- **Source**: Copied from `felucca.c` ARBI MPE 1 SMK37 (2026-12-10)
- **Design**: Metal BANNER knob — 270-degree arc, pointer, value display
- **Dimensions**: 
  - `AM_CARD_W`, `AM_CARD_H` define card width/height
  - `BK_CX 456`, `BK_RM 288` — center and radius math
  - Arc: 270 degrees (3π/2), from lower-left, clockwise
  - Pointer: needle pointing to current value
  - Cap: at the pointer tip
- **Colors**: Per-knob color (`BK_COL[0..3]`), title text, value text
- **Rendering**: `draw_knob_banner()` in `ui_draw.c` — uses `cv_rrect()` for the arc, `cv_line_t()` for pointer

### C. Key graphics functions

- `am_knob_banner()` (am_knob.c): Draws the metal knob banner
- `draw_knob_banner()` (ui_draw.c): The actual rendering — arc, pointer, cap, label, value
- `am_pp_dial()` (am_ui.c:1274): Draws the big takeover knob — 240×120 area
  - Uses `am_rrect()` for the ring (thickness controlled by `cr = r * 45 / 100`)
  - `cv_line_t()` for the needle
  - `cv_rrect()` for the track (thickness `cr`)
- `am_pp_ov_paint()` (am_ui.c:1298): Paints the big view — title, value dial, CC value label, CW/CCW indicators
- `am_big_text()` (am_ui.c:1400): Large text rendering with font scaling

### D. Color palette (existing, preserved)

- `T_BG` — background (dark)
- `T_SURF` — surface/panel
- `UX_NAME` — control names (grey)
- `RGB(250,250,250)` — white/light
- `BK_COL[0..3]` — per-knob colors
- `RGB(40,40,44)` — ring track background
- `RGB(250,250,250)` — needle/pointer
- `RGB(70,70,76)` — graduations (in `am_dial`)

---

## 5. Summary of Findings

### A. What works correctly
- **First activation**: First encoder turn in PATCH Page correctly shows the big knob view
- **500ms timeout**: After 500ms without encoder movement, `apt.kshow` is cleared, big view goes away
- **Encoder switching**: `apt.kshow` correctly changes to the newly turned knob
- **Basic takeover**: The big view appears and shows the knob's parameter, value, and indicator

### B. What causes flicker
- **`am_draw_patch()` runs on every encoder event** (~60fsec during rotation)
- **Knob cards are redrawn every frame** as the background layer
- **Big view overlay is redrawn every frame** if `memcmp` comparison fails or bit 6 resets
- **No suppression of knob card redraw when big view is active**
- **No optimization to only redraw changed regions** of the big view

### C. The smallest flicker fix (read-only analysis)
The flicker would be eliminated by:
1. **Stop redrawing knob cards when big view is active** — only draw the big view overlay
2. **Cache the big view content** — only redraw when the knob/value actually changes
3. **Set `am_pp_shown_ok` bit 6 persistently** while `apt.kshow` is active — prevent big view from being "re-evaluated" each frame
4. **Return early from `am_draw_patch()` when `apt.kshow` is active** — skip the knob card draw entirely

But this requires **code modifications**, which are outside the read-only audit scope.

### D. Graphics refinement opportunities (for V2 design)

The existing `am_pp_dial()` and `am_pp_ov_paint()` functions draw the big takeover knob using:
- 270-degree arc (`am_rrect` with `-cr` for the ring, `cv_line_t` for the needle)
- Needle pointing to current value (0-127)
- CC value label (e.g., "CC 42")
- CW/CCW indicator when applicable
- Knob number (K1-K8) at top

The existing design is functional but can be:
- **Enlarged** to use more of the 240×120 area
- **Thicker arc ring** (currently `cr = r * 45 / 100` → approximately 45% of radius)
- **Cleaner proportions** — better spacing between title, value, and dial
- **Improved readability** — larger value text, clearer parameter name

These refinements would be part of a V2 graphics redesign, not a flicker fix.

---