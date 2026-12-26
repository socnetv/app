# Signed Network Analysis / Structural Balance (WS18)

## Goal

First-class support for signed networks — graphs where edge sign (not just magnitude) is
meaningful: friend/enemy, trust/distrust, alliance/conflict. Covers the full chain from "don't
silently corrupt results on negative weights" through dedicated signed-graph algorithms:
Bellman-Ford/Johnson's-based distances, purpose-built signed centrality measures, and
Heider/Cartwright-Harary structural balance analysis on triads.

## Status

Tracked by #284. **P0-P4 implemented** (P0-P3 shipped in v3.8; P4 is on develop, pending the 3.9
release). #304 (clusterizable / two-faction test) is implemented and wired end to end (engine, CLI
kernel, report, menu, Control Panel). #303 (directed balance semantics), the frustration index and
the faction coloring/layout of #307 are done (2026-12-26); only the items under Scoped, not started
remain - see What Remains Open.

## What WS18 Delivered

- **P0 — Parser support for negative edge weights** (#285) — DL and Adjacency (one-mode) parsers
  silently dropped negative-weight edges (`edgeWeight > 0` gate); fixed to `!= 0`, matching the
  other five formats. Golden coverage in all 7 supported formats, plus IO-roundtrip coverage.
- **P1 — Guard existing distance-based measures against negative weights** (#277) — Dijkstra is
  mathematically undefined for negative weights; every distance-derived measure now refuses
  cleanly via `Graph::negativeWeightsDetected()` instead of silently returning wrong numbers. All
  15 real call sites of `graphDistancesGeodesic()` guarded.
- **P2 — Johnson's algorithm** (negative-weight-safe shortest paths) — a global Bellman-Ford
  potential pass reweights edges non-negative, then the existing `dijkstraSSSP()` runs unmodified;
  negative-cycle detection falls out for free. Opt-in via `Graph::graphDistancesGeodesicSigned()`,
  not a silent auto-switch. GUI wiring on the four affected Graph-distances actions (Distance,
  Average Distance, Geodesic Distances Matrix, Diameter), each offering the upgrade on refusal.
  Two real bugs found and fixed along the way (a `dist_w > 0` vs `>= 0` Dijkstra edge case; a
  compute-mode cache not invalidating across plain/signed switches).
- **P3 — Signed-specific centrality measures**: signed degree centrality (#300 — pos/neg/ratio/net
  variants, out-degree only) and PN centrality (#301, Everett & Borgatti 2014 — binary ±1 model,
  three modes `all`/`out`/`in` depending on directedness). Both fully wired end-to-end: engine
  (`graph_centrality_signed_degree.cpp`, `graph_centrality_pn.cpp`), CLI kernel
  (`kernel_prominence_v4.cpp`), GUI (menu actions, dialogs, Prominence toolbox combo — deliberately
  excluded from "Visualize by prominence index" and Node Find, since neither measure has a single
  standardized score), reporting, and WS12 `--interactive-script` commands
  (`report-centrality-degree-signed`, `report-centrality-pn`). Both independently verified against
  an established outside reference implementation, not just self-consistency.
- **P4 — Structural balance (Heider/Cartwright-Harary)** (#305): classifies each closed triad
  (all 3 dyads present) as **balanced** or **unbalanced** by the product-of-signs rule (positive
  product ⇔ balanced; equivalently 0 or 2 negative edges is balanced, 1 or 3 is not), plus a
  network-level **balance ratio** (fraction of balanced closed triads). Open triads (fewer than 3
  dyads present) are counted separately, excluded from the ratio. Undirected, signed graphs only
  - refuses cleanly (`Graph::graphStructuralBalance()`) on a directed graph or one with no
  negative-weight edge at all (the latter would otherwise trivially report 100%-balanced, a
  misleading result masking the absence of any signed structure to classify). A deliberately
  separate O(n³) pass (`graph_structural_balance.cpp`), not a dimension bolted onto
  `graphTriadCensus()`'s MAN classifier. Wired end-to-end: engine, CLI kernel
  (`kernel_signed_v10.cpp`), report writer (`writeStructuralBalance()`), GUI (menu action under
  Communities/Subgroups, Control Panel "Communities" combo entry - #307's non-layout scope).
  Independently verified against a from-scratch Python triad enumeration and cross-checked
  against R's `signnet` package's scoping convention (complete triangles only, matching
  `count_signed_triangles()`/`balance_score()`).
- Current signed-network architecture (Johnson's engine, `PNMode`, signed matrix construction)
  lives in [`README_DEVELOPER_NOTES.md`](../README_DEVELOPER_NOTES.md), not here.

**Unrelated fix found and landed along the way (#283):** cross-checking `dijkstraSSSP()` against
an independent library while building P2 surfaced a real BC bug in the existing (unsigned)
Dijkstra path, pre-dating this workstream. Fixed separately (`f6076bc7`).

## Known Gaps

- **What's This/tooltip text audit** — all 16 pre-existing centrality/prestige `QAction`s predate
  the richer Meaning/When to use/Weights/Compare-to doc-comment convention; signed degree and PN's
  own text follows it, but upgrading the other 15 is a separate, sizeable audit, not done here.
- **Signed geodesic distance semantics** — on a signed graph an individual shortest distance can
  itself be negative (confirmed on `Signed_Dir_N4_NoCycle.paj`, B→C = -2). Whether "Average
  Distance"/"Diameter" framing/wording still makes sense for a signed graph is undecided; applies
  to all four P2 GUI actions.

## What Remains Open

**Done — Clusterizable / two-faction test** (#304): structural balance's strong theorem: a
fully-balanced signed graph is exactly two mutually-hostile, internally-friendly factions.
**Genuinely distinct from P4's triad ratio above, not a bigger version of it** — a network can
have zero closed triads at all (e.g. a 4-cycle A-B-C-D-A with signs +,+,+,-, only 4 of 6 pairs
tied) and still fail clusterizability, because full balance is a property of every cycle in the
graph, not just 3-vertex ones. Scoped algorithm: BFS/2-coloring walk (same shape as the classic
bipartite-check algorithm — positive edge means same faction as neighbor, negative edge means
opposite faction, a forced contradiction means not clusterizable), O(V+E) per component. This is
the correct/efficient algorithm for the plain yes/no + partition question, not a simplification —
nothing faster exists because the question itself is polynomial-time easy. GUI wiring (menu +
Control Panel entry) is in scope for #304 itself, unlike P4 which deferred it to #307.
Faction-based node coloring on the canvas is explicitly **out** of #304's scope and pushed to
#307 instead: it doesn't fit the existing "Layout by Prominence Index → Node Color" mechanism,
which maps a continuous score to a red/blue hue gradient (`graph_layouts_basic.cpp`), not a clean
fit for a binary 0/1 faction value — needs its own small, dedicated coloring path.

**#304 performance check** (2026-12-26, Apple M5, arm64). Fixture: 2000 nodes, 14000 edges, connected,
signed, fixed seed; the `balanced` variant has two factions (clusterizable, so the whole graph is
walked), the `unbalanced` variant has one edge's sign flipped (not clusterizable, so the walk stops
at the first contradiction). Times are `graphClusterizability()` alone, graph already loaded,
median of 50 runs, in ms:

| | balanced | unbalanced |
|---|---|---|
| SocNetV, optimized (`-O2`) | 1.45 | 0.32 |
| SocNetV, unoptimized (default CMake build) | 10.2 | 1.7 |
| Plain scripting-language BFS 2-coloring, adjacency prebuilt | 0.93 | 0.39 |
| Same BFS in a second scripting language | 1.95 | 0.80 |
| General graph library, connected components of the signed double cover | 1.41 | 1.50 |
| Compiled graph library, same double-cover method | 0.17 | 0.06 |

Every outside implementation was checked against the same fixture first and gave the same
yes/no answer (balanced: clusterizable; unbalanced: not) as SocNetV. The two methods differ: BFS
2-coloring as above, and the double cover (each vertex doubled; a positive tie joins like copies, a
negative tie joins unlike copies; balanced exactly when no vertex shares a component with its own
copy). The figure the code comment used to quote (22 ms) was an unoptimized-build number; the
optimized figure is about 1.5 ms. SocNetV's walk is in the same range as an interpreted BFS and
roughly 8x the compiled library, the gap being per-vertex hash lookups (`QHash` faction map,
`vertexPtr()`); at this size that is not worth optimizing. The harness is a throwaway program
outside the repo that links the CLI's objects.

**Scoped, not started**, each needing its own scoping pass before implementation:

- ~~**Directed-graph balance semantics** (#303)~~ — **done (2026-12-26).** Decision: balance is read
  on the semicycles (Cartwright and Harary): the direction of a tie is ignored and each pair of
  actors has one sign. A pair with a positive tie one way and a negative tie the other has no sign:
  its triads are "undefined" (a sixth bucket, left out of the balance ratio), the pair is listed,
  and the network is not clusterizable. A negative tie of an actor to itself also blocks
  clusterizability. Triad-type classes for directed triads (as in the MAN census) were considered
  and not taken: the literature there is much less settled. All three algorithms read one
  `SignedSemigraph` view (`src/graph/clustering/signed_semigraph.{h,cpp}`). Verified against a
  from-scratch Python enumeration and an outside signed-network package on the collapsed graph;
  new fixtures `Signed_Dir_N6_Semicycle_Balanced/Unbalanced` with golden and io-roundtrip baselines.
  The 12 directed `signed` baselines were regenerated: the 9 with a negative tie now compute
  balance (they used to be refused as "directed"); the 3 unsigned ones now say "unsigned".
- ~~**#307's layout-exploration remainder**~~ — **done (2026-12-26).** No existing layout mechanism
  fitted a binary per-node value (the prominence-color layout maps a continuous score to a hue
  gradient), so two dedicated Layout-menu actions were added: **Layout by faction** (the two sides
  of a best split on two circles side by side, radius 0.42 of the canvas radius, centers 0.5 of it
  left and right) and **Color by faction** (side 0 blue `#2e86de`, side 1 orange `#e67e22`). The
  source of the sides is the frustration index's best split, which is the factions themselves when
  the network is balanced (index 0), so one path serves balanced and unbalanced networks; the
  status bar says which, and how many ties disagree. `Graph::layoutFactionPositions()` /
  `layoutFactionColors()` in `graph_layouts_basic.cpp`; scripts `layout-faction`,
  `layout-faction-color`. Checked in an offscreen run on `Signed_Undir_N8_Frustration`: saved
  GraphML shows nodes 1-4 on the left circle (blue) and 5-8 on the right (orange). Not covered by an
  automated canvas test - none exists yet (see the WS6 canvas-correctness gap).
- ~~**Frustration index**~~ — **done (2026-12-26).** The minimum number of ties that disagree with a
  split into two sides (equivalently, to remove or re-sign to reach balance). NP-hard, and no
  LP/ILP solver is available, so: exact search over all splits of each component's 2-core up to 28
  actors (Gray-code enumeration, parallel; about 0.15 s at 28 in an optimized build), seeded
  simulated annealing beyond that, reported as an upper bound. Also the **weighted** index (sum of
  |w| of the disagreeing ties) and the degree of balance (1 - index/ties, and the weighted
  counterpart) - the graded measure this list used to call unfiled. Stores a best split per actor
  (`GraphVertex::bestSplit()`), the source for the faction coloring/layout of #307. Verification:
  brute force over all splits on 300 random networks (directed, weighted, conflicted pairs): all
  agree on the index, the weighted index, the pair count and the total weight, and each reported
  split realises its index; the heuristic matched the exact search on 30 of 30 random networks of
  14-27 actors, and on a 2000-actor, 14093-tie network with planted sign flips it stayed at or
  below the number planted (50 -> 50, 300 -> 294, 1500 -> 1355) in about 0.13 s. Fixture
  `Signed_Undir_N8_Frustration` (index 3, weighted 3 of total 33) in the golden and io-roundtrip
  suites; the heuristic path has no golden file, since an annealing result may differ by platform.
  A walk/spectral balance measure (matrix exponential) is not planned.

Each phase gets its own issue once actually scoped, per this repo's usual discipline.
