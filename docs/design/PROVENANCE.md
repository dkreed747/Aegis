# Design handoff provenance

Extracted from `Aegis Robotic Mission Console.zip`, the design bundle delivered
for Aegis 2.0. The zip itself is gitignored; this directory holds the parts that
are engineering input rather than prototype scaffolding.

## Committed

| File | What it is |
| --- | --- |
| `README.md` | **The specification.** Exact color tokens for both themes, every panel, every interaction, exact px sizes, the 13-channel list, the state-shape list, and the WebGL lifecycle notes learned in prototyping. This is the authoritative document. |
| `Aegis Console v3.dc.html` | The final hi-fi design. A React-like prototype in a design-tool runtime — read it for exact values, do not ship it. |
| `aegis-world.js` | The `<aegis-world>` three.js scene. Reference for the production component, not a drop-in: see the port notes below. |

## Deliberately not committed

- `vendor/three.js` (r121) and `vendor/orbitControls.js` — 1.2 MB of a
  four-year-old three.js that only existed so the prototype ran offline.
  Production takes `three` from npm.
- `archive/Aegis Console v1.dc.html`, `archive/…v2.dc.html` — superseded layout
  studies, kept as design history. Ask the designer if you need them.

The complete original zip should be attached to the tracking GitLab issue so
nothing is lost.

## Reading `aegis-world.js`

It is written against three.js **r121 globals** and will not run on a modern
`three` unchanged. Two categories of breakage, plus one bug not to reproduce:

**Renamed** — the `*BufferGeometry` aliases were dropped in r150+:
`CylinderBufferGeometry` (L18, L125), `SphereBufferGeometry` (L20, L21),
`PlaneBufferGeometry` (L101), `BoxBufferGeometry` (L127, L129),
`TorusBufferGeometry` (L151), `OctahedronBufferGeometry` (L164) — all lose the
`Buffer` infix.

**Removed** — L110-113 uses the legacy `Geometry` class (`fg.vertices.forEach`),
deleted in r125. Rewrite over `geometry.attributes.position` with
`setY`/`needsUpdate`/`computeVertexNormals()`.

**Behavioral drift not listed in the bundle:** color management defaults on
from r152 and light-intensity units changed in r155, so the theme hexes
(L12-15) and the two light intensities (L96-97) will render differently and
need re-tuning. `GridHelper` bakes its colors into a vertex attribute, so
`grid.material.color.setHex()` silently does nothing on a theme change —
rebuild the helper instead.

**A bug not to port:** `_apply()` (L188-207) runs on every attribute change and
allocates two `CanvasTexture`s per call, disposing neither. At 24 Hz that is 48
leaked GPU textures per second. Nobody noticed because the prototype's
attributes were static. Split it into a rare `applyTheme()` that may allocate
and a per-frame `applyPose()` that must not, and move the depth/altitude labels
to `CSS2DRenderer` so the texture churn disappears entirely.
