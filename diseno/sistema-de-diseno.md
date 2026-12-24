---
name: E-Paper System
colors:
  surface: '#f9f9f7'
  surface-dim: '#dadad8'
  surface-bright: '#f9f9f7'
  surface-container-lowest: '#ffffff'
  surface-container-low: '#f4f4f2'
  surface-container: '#eeeeec'
  surface-container-high: '#e8e8e6'
  surface-container-highest: '#e2e3e1'
  on-surface: '#1a1c1b'
  on-surface-variant: '#444748'
  inverse-surface: '#2f3130'
  inverse-on-surface: '#f1f1ef'
  outline: '#747878'
  outline-variant: '#c4c7c7'
  surface-tint: '#5f5e5e'
  primary: '#000000'
  on-primary: '#ffffff'
  primary-container: '#1c1b1b'
  on-primary-container: '#858383'
  inverse-primary: '#c8c6c5'
  secondary: '#5f5f59'
  on-secondary: '#ffffff'
  secondary-container: '#e1e0d9'
  on-secondary-container: '#63635e'
  tertiary: '#000000'
  on-tertiary: '#ffffff'
  tertiary-container: '#1b1c17'
  on-tertiary-container: '#84847c'
  error: '#ba1a1a'
  on-error: '#ffffff'
  error-container: '#ffdad6'
  on-error-container: '#93000a'
  primary-fixed: '#e5e2e1'
  primary-fixed-dim: '#c8c6c5'
  on-primary-fixed: '#1c1b1b'
  on-primary-fixed-variant: '#474646'
  secondary-fixed: '#e4e2dc'
  secondary-fixed-dim: '#c8c6c0'
  on-secondary-fixed: '#1b1c18'
  on-secondary-fixed-variant: '#474742'
  tertiary-fixed: '#e4e3d9'
  tertiary-fixed-dim: '#c8c7be'
  on-tertiary-fixed: '#1b1c17'
  on-tertiary-fixed-variant: '#474741'
  background: '#f9f9f7'
  on-background: '#1a1c1b'
  surface-variant: '#e2e3e1'
typography:
  display-lg:
    fontFamily: Newsreader
    fontSize: 3.5rem
    fontWeight: '400'
    lineHeight: 3.75rem
    letterSpacing: -0.02em
  display-lg-mobile:
    fontFamily: Newsreader
    fontSize: 2.25rem
    fontWeight: '400'
    lineHeight: 2.5rem
    letterSpacing: -0.015em
  headline-lg:
    fontFamily: Newsreader
    fontSize: 2rem
    fontWeight: '400'
    lineHeight: 2.375rem
    letterSpacing: -0.01em
  headline-md:
    fontFamily: Hanken Grotesk
    fontSize: 1.375rem
    fontWeight: '600'
    lineHeight: 1.75rem
    letterSpacing: -0.01em
  headline-sm:
    fontFamily: Hanken Grotesk
    fontSize: 1.125rem
    fontWeight: '500'
    lineHeight: 1.5rem
    letterSpacing: '0'
  body-lg:
    fontFamily: Newsreader
    fontSize: 1.125rem
    fontWeight: '400'
    lineHeight: 1.75rem
    letterSpacing: '0'
  body-md:
    fontFamily: Hanken Grotesk
    fontSize: 0.9375rem
    fontWeight: '400'
    lineHeight: 1.45rem
    letterSpacing: 0.005em
  body-sm:
    fontFamily: Hanken Grotesk
    fontSize: 0.8125rem
    fontWeight: '400'
    lineHeight: 1.25rem
    letterSpacing: 0.01em
  label-md:
    fontFamily: JetBrains Mono
    fontSize: 0.8125rem
    fontWeight: '500'
    lineHeight: 1rem
    letterSpacing: 0.04em
  label-sm:
    fontFamily: JetBrains Mono
    fontSize: 0.6875rem
    fontWeight: '400'
    lineHeight: 0.875rem
    letterSpacing: 0.06em
spacing:
  gutter: 1.25rem
  gutter-mobile: 0.75rem
  margin: 2.5rem
  margin-mobile: 1rem
  space-xs: 0.25rem
  space-sm: 0.5rem
  space-md: 1rem
  space-lg: 1.75rem
  space-xl: 3rem
---

> **Histórico.** Es el primer sistema de diseño, en inglés, de antes de que hubiera aparato. El que
> vale hoy es [la línea de diseño](linea-de-diseno.md).

> **Desde el 22-12-2026, en el aparato manda [`linea-de-diseno.md`](linea-de-diseno.md)**
> allí donde contradiga a este documento (sombras duras, tipografía de los
> nombres, tarjetas).

## Brand & Style

This design system establishes an ultra-refined, literary operating environment engineered for reflective display surfaces and distraction-free digital hardware. Inspired by the clarity of modernist Swiss graphic design and the tactile quietude of pristine archival book paper, the interface eschews the crude, noisy artifacts of vintage dithering in favor of razor-sharp vector precision, deliberate typographic tension, and quiet, high-legibility structure.

The personality balances architectural restraint with editorial warmth: contemplative, authoritative, tactile, and uncompromisingly legible. The emotional tone evokes the focus of reading a beautifully typeset broadsheet or handling an exceptional mechanical instrument. Structural framing relies on hairline rules, asymmetric editorial grids, and monospaced diagnostic accents set against calm, open plains of pale warm paper.

## Colors

The chromatic architecture strictly honors the physics of electrophoretic displays and ambient paper reading. There are no vibrant spectral hues; hierarchy is achieved entirely through calibrated micro-tonal density steps.

- **Primary (`#121212` Obsidian Ink):** Formulated as deep, mineral carbon for primary letterforms, solid navigational anchors, active states, and structural baseline rules.
- **Secondary (`#575752` Slate Charcoal):** Medium-density graphite tone for secondary narrative text, supporting metadata keys, and secondary icons. Maintains full contrast ratios against the substrate.
- **Tertiary (`#8c8c84` Ash Mineral):** Used for subdued technical annotations, timestamps, de-emphasized status indices, and peripheral breadcrumbs.
- **Neutral Substrate (`#fbfbf9` Archival Bone):** The default canvas base—a gentle, unbleached warm vellum tone designed to eliminate eye fatigue and backlight harshness.
- **Structural Rules (`#e5e5e0` Warm Hairline):** Subtle, non-intrusive gray delineator lines that define component bounds without visual heaviness.

## Typography

Typographic hierarchy rests on a deliberate tripartite engine:
1. **Editorial Presence (Newsreader):** Literary serif carrying organic warmth, optical ink traps, and traditional editorial authority for long-form passages and display headers.
2. **System Precision (Hanken Grotesk):** Neutral, high-x-height grotesk delivering instant recognition across lists, settings, dialogues, and interface labels.
3. **Hardware Diagnostics (JetBrains Mono):** Monospaced technical voice for page numbers, system telemetry, memory stats, keyboard shortcuts, and document indices.

All uppercase monospaced labels must feature explicit letter-spacing for crisp rasterization on physical electrophoretic panels. Avoid italicized sans-serif; reserve italics strictly for serif prose quotes or literary emphasis.

## Layout & Spacing

The structural layout utilizes a strict, proportional column structure reminiscent of editorial broadsheet design:
- **Desktop / Tablet Landscape:** 12-column fluid grid framed within generous outer margins (`2.5rem`), allowing the paper surface to breathe. Sections and multi-panel columns are delineated by single-pixel hairline vertical dividers rather than cards or boxed surfaces.
- **Handheld / Portrait:** 4-column fluid layout with reduced margins (`1rem`) and unified vertical gutters (`0.75rem`), prioritizing maximum readable line length (60–75 characters for serif body reading).

Negative space is treated as physical paper mass. Spacing rhythm is driven by an absolute 4px/8px modular base. Elements must snap strictly to grid divisions; floating or staggered multi-layer offsets are forbidden to prevent visual clutter and refresh ghosting.

## Elevation & Depth

True to electronic paper and physical print realities, volumetric drop shadows and blur-based glassmorphism are completely rejected. Elevation is communicated through three planar techniques:

1. **Structural Hairlines:** 1px solid boundaries using `#e5e5e0` create razor-sharp separation between panels, sidebars, and structural headers without introducing visual weight.
2. **Ink Inversion (Active/Focus States):** Primary elevation or focused selection is indicated by absolute contrast inversion: a `#121212` obsidian field filled with `#fbfbf9` bone typography.
3. **Double-Line Borders:** For modal dialogs and alert panels requiring tactile prominence, a classic editorial double border (1px outer, 2px white gap, 1px inner) provides spatial authority and instant foreground separation.

## Shapes

The design system enforces absolute square architecture (`roundedness: 0`). 

Corners are razor-sharp 90-degree right angles across all containers, inputs, buttons, sheets, and tags. This honors the physical lineage of cut paper sheets, printed broadsheet rules, and technical hardware displays. Curves, rounded pills, and organic radiuses are strictly excluded to preserve architectural discipline and crisp pixel alignment.

## Components

### Buttons & Interactive Triggers
- **Primary:** Solid `#121212` background, sharp 90-degree corners, text set in `label-md` uppercase `#fbfbf9` with `space-sm` vertical and `space-md` horizontal padding.
- **Secondary / Outline:** Transparent background, 1px solid `#121212` border, Obsidian text.
- **Ghost / Action:** Transparent background, 1px solid transparent border. On hover/focus, renders an underline rule beneath the text label.
- **Status / Inverted Action:** Inverts background and text instantly on selection; no transition fades.

### Data Chips & Metadata Tags
- Bordered with 1px `#e5e5e0` or `#121212`.
- Typeset in `label-sm` monospaced type with square delimiters (e.g., `[ 01/REF ]`, `SEC: 04`).
- Unfilled interior with zero corner radius.

### Input Fields & Search Bars
- Underline-only or full 1px `#121212` border.
- Background remains pure `#fbfbf9`.
- Input text typeset in `body-md` with accompanying monospaced metadata labels floating above in `label-sm` `#575752`.
- Focus state thickens baseline from 1px to 2px solid `#121212`. No focus rings or colored halos.

### Cards & Content Modules
- Unfilled surfaces; depth is never created through grey container fills.
- Modules sit directly on the neutral canvas separated by 1px horizontal and vertical `#e5e5e0` rules.
- Card titles utilize `headline-sm` or `headline-md` paired with a monospaced catalog index (e.g., `DOC. 082`).

### Checkboxes & Radio Controls
- **Checkboxes:** Exact 14x14px square, 1.5px `#121212` border. Checked state renders a solid centered 8x8px square dot.
- **Radios:** 14x14px diamond (rotated square), 1.5px `#121212` border. Selected state fills the inner diamond.

### Lists & Tables
- Dense, structured rows bounded by single-pixel horizontal `#e5e5e0` hairlines.
- Alternating row zebra fills are avoided; hierarchy is indicated by monospaced left-aligned indices (`001`, `002`), bold headings, and right-aligned numeric data in JetBrains Mono.

### Hardware-Inspired Additions
- **System Top Bar:** Fixed hairline rule separating active mode, battery percentage in bracketed format `[■■■■□ 82%]`, current chapter, and system clock.
- **Reading Progress Spine:** Vertical 1px indicator line along the canvas edge with an obsidian mark denoting exact document position.
