# Flag resources

Resources are eagerly loaded once by ArdaGen through Flag::loadResources.
Failed initialization publishes nothing and can be retried. Subsequent successful
initialization calls reuse the collection; restarting is required to reload files.

Backgrounds are numbered 0�99, with gaps allowed, and must be 82x52 TGA images.
Symbols use the same numbering scheme and must be 52x52 TGA images.
Each image requires a matching .txt file containing one non-comment data line.

Background metadata has four semicolon-separated fields, with an optional trailing
semicolon:

RGB=role|RGB=role;symbolRole;applySymbol;schemeA,schemeB;

Example:
0,0,0=field|255,255,255=separator;symbol;true;maritime,jewel;

Every source RGB colour, including transparent pixels, needs an explicit mapping.
RGB channels are integers 0-255. Regions mapped to the same role share one
replacement colour. Background roles are field, secondary, separator, accent,
and detail; the symbol role supplies emblem colours. The old p1/p2/p3/s1 pools
and sidecar format are retired; templates now explicitly list permitted schemes.

## Colour families and schemes

colour_groups.txt defines named families as name;R,G,B;R,G,B;...;.
There are light, medium and dark families for twelve chromatic hues, with six
shades each, plus eight neutral families with three shades each (240 total).
Names such as blue_dark and blue_light directly express hue and lightness.

colour_schemes.txt defines name;role=familyA,familyB|role=familyC;.
The twelve schemes cover maritime, forest, earth, jewel, warm, cool, monochrome,
sunset, pastel_warm, pastel_cool, pastel_garden and high_contrast. Every permitted
template/scheme pair must cover its used background roles and its symbol role.

Generation chooses a permitted scheme uniformly, then tries a complete assignment:
families are shuffled before their shades, so family size gives no extra weight.
Distinct background roles must have Manhattan RGB distance at least 90. A
randomized backtracking search stops after 4096 candidate visits. Each permitted
pair has an eagerly validated cached assignment, used if the runtime budget runs
out. No partial assignment is painted and the threshold is never relaxed.

The chosen scheme also supplies the symbol palette. Geometry-guided placement
first tries this palette; if no candidate succeeds, a second pass permits black
or white while retaining the same composition treatment and background. Original
colours on non-recolourable symbols remain subject to the same contrast checks.

Fixed offsets and scales are no longer used. Symbols are placed dynamically
without clipping. Booleans must be true or false. Backgrounds are opaque; symbol alpha is
composited over the background, including partially transparent edges.

Symbol metadata is replaceColour;allowedIdeologies;minSize;preferredSize;maxSize;,
for example true;democratic,neutrality;13;26;48;.
Sizes are integers in [1,82], ordered minimum <= preferred <= maximum, measuring
the longest visible dimension on the native flag. Transparent padding is cropped
at loading, and aspect ratio is preserved. Fully transparent symbols are invalid.
Names are none, fascism, democratic, communism, neutrality (case-sensitive).
The comma-separated list is required and nonempty; whitespace is trimmed and duplicates ignored.
none means the literal NONE ideology, not a wildcard. Only matching symbols are selected.
If none match, the background is kept without a symbol.
The first field true recolours all visible pixels using
the background's symbol palette; false preserves original RGB.
The legacy flag_types.txt is retained for reference and is not loaded.

Placement tries at most four eligible symbols in random order. Each tries up to
nine sizes per role, starting nearest its preferred size, at geometry-derived
anchors. Recolourable symbols try distinct palette colours in random order;
other symbols keep their RGB. Core pixels (alpha >=128) and their four-connected
exterior neighbours, including holes, are compared with the unchanged background.
At most 2% of those comparisons may have Manhattan RGB distance below 90.
Low-alpha fringe pixels do not affect acceptance but retain alpha when blended.
The first passing candidate is used; otherwise the background is kept alone.
This is a bounded heuristic, not proof that an omitted symbol cannot fit.

## Geometry-guided composition

Original placeholder regions are analysed once at loading, before recolouring.
Substantial enclosed regions (at least 4% of the flag) with at least 90% reflection
agreement on both axes establish focal centres. Central and innermost regions
take precedence; otherwise the largest enclosed symmetric region is used.
Core pixels of a main symbol must remain inside that region with a one-pixel
clearance. A failed main placement tries other sizes, colours and symbols at the
same centre, then omits; it never drifts sideways to pass contrast checks.

Focal layouts select a small corner treatment 15% of the time, otherwise the
central treatment. Pure horizontal/vertical bands are detected with 98% row or
column agreement and minimum band width eight pixels. Their treatment weights
are 60% flag centre, 30% noncentral band centres along the shared midline, and
10% inset corners. No noncentral band transfers its weight to the flag centre.
Other layouts try the flag centre, then axis-aligned substantial region centres,
then small corners. Equivalent alternatives are randomized.

Corner symbols are inset two pixels from the flag edge, cannot overlap a focal
region, and use four pixels up to half the symbol's preferred size. They may
therefore render below the metadata minimum. Failed corner treatments omit the
symbol. The percentages describe treatment attempts, not guaranteed placements.
All placements preserve aspect ratio and fit wholly inside the flag. Local
contrast, transparent-hole checks, ideology filtering and compositing are unchanged.

All supplied symbols initially allow all five ideologies. Restrict individual lists
in their sidecars as desired and restart to reload resources. Flag generation requires
an explicit Arda::Utils::Ideology argument; changing a country ideology regenerates
the complete flag during imports, HOI4 politics, and ruling-party editor changes.

## Geometric collection (20-39)

These opaque 82x52 presets use scheme field and separator roles. Presets 20-31 are complete geometric designs; 32-39 reserve a clear,
single-colour area for a generated symbol. Repeated regions with the
same placeholder RGB retain the same replacement colour.
The areas listed below describe the original geometry only: dynamic placement
searches the entire flag, and does not follow the former offsets or sizes.

| ID | Design | Symbol area |
| --- | --- | --- |
| 20 | Nordic cross | None |
| 21 | Bordered centered cross | None |
| 22 | Saltire on a uniform field | None |
| 23 | Diagonal bicolour | None |
| 24 | Diagonal separator between two fields | None |
| 25 | Diagonal triband | None |
| 26 | Alternating quartered fields | None |
| 27 | Eight alternating triangular sectors | None |
| 28 | Horizontal diamond | None |
| 29 | Zigzag hoist/fly division | None |
| 30 | Nested chevrons pointing toward the fly | None |
| 31 | Hoist band and three fly stripes | None |
| 32 | Canton over a horizontal bicolour | Canton, 13px |
| 33 | Hoist panel with diagonally divided fly | Hoist panel, 18px |
| 34 | Ringed central disc | Disc, 22px |
| 35 | Central diamond | Diamond, 22px |
| 36 | Bordered central pale | Vertical panel, 26px |
| 37 | Broad central horizontal band | Central band, 26px |
| 38 | Shield silhouette | Shield, 20px |
| 39 | Bordered square offset toward the hoist | Square, 18px |

## Original procedural symbols (11-30)

Twenty additional recolourable symbols cover celestial, botanical, landscape,
and abstract heraldic motifs. They were constructed from original geometric
primitives without imported images, fonts, icon packs, or traced artwork.
The editable SVGs and individual construction recipes are documented in
[symbol_presets/sources/README.md](symbol_presets/sources/README.md).

Each symbol has a transparent 52x52 TGA, a matching sidecar allowing all five
ideologies, and an SVG source. Sources are kept for editing and provenance;
runtime loading still uses the numbered TGA/TXT pairs. Restart to load them.

## Intricate geometric symbols (31-50)

Twenty further original symbols add compass roses, a circle of eight stars,
orbital frames, interlaced ribbons, angular knots, and negative-space medallions.
Each has a transparent 52x52 TGA, a recolourable sidecar allowing all five
ideologies, and an editable SVG in symbol_presets/sources. Detailed designs use
28/40/48 size preferences; simpler designs use 18/32/48. The source catalogue
records each construction. Existing geometry-guided placement and scheme colour
selection apply, including omission when an emblem cannot fit a focal region.
