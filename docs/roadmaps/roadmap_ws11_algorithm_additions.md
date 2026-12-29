# Algorithm Additions (WS11)

## Goal

Implement algorithm-family feature requests that don't fit any existing workstream: WS5 (Matrices
Modernization) is explicitly scoped to matrix *storage/performance*, not new algorithms; WS9
(Graph Exploration) is a completed workstream. WS11 is pure numerical/graph-theory implementation
on top of already-stable infrastructure, not architecture.

## Status

**Started.** Four items shipped so far — see What WS11 Delivered. Everything else in this doc
(cohesive subgroups, more clustering algorithms, structural equivalence) is still untouched.

## Background

New analysis algorithms requested against the existing `src/graph/` algorithm-slice architecture —
algorithm slices stay QtCore only, no UI construction in the slice itself; rendering/reporting
lives in `src/graph/ui/` and `src/graph/reporting/`. Grouped below by which existing slice
directory each would live in.

## What WS11 Delivered

- **#7 — Network connectivity metric.** Local vertex connectivity κ(s,t) between an actor pair —
  the minimum number of other nodes whose removal disconnects them — via Menger's theorem: κ(s,t)
  equals the max number of internally vertex-disjoint s→t paths, computed as a max-flow problem on
  a vertex-split network (split each vertex into in/out nodes joined by a capacity-1 edge, so a
  unit of flow through a vertex "costs" one removal). Also covers global vertex connectivity
  κ(G) = min over all non-adjacent pairs of κ(s,t), with a cheap upper bound from the minimum
  vertex degree (Whitney's inequality) to prune most pairs before running max-flow on them. For
  directed networks, asks the user weak vs. strong (see #272) and applies that choice to both the
  local and global computation. Distinct from the existing edge-based cohesion measures.
- **#272 — Connectedness only checks weak connectivity for directed networks.** Not a new
  algorithm — a bug-fix/polish pass on the existing "Connectedness" feature, tracked here because
  it produces `Graph::graphStronglyConnectedComponents()` (Tarjan's SCC), which #7's "strong" mode
  depends on. Also fixes a dead `connectivityMenu` menu member, a result message pointing at a
  menu path that doesn't exist, and a missing help-text entry for "Connectedness" in the Cohesion
  toolbox dropdown.

Three follow-on visualizations surfaced by this work are noted below under What Remains Open
(Cohesion), not yet filed or scoped.

- **#278 — `graphConnectivity()` hung on moderate sparse networks, ignored Cancel. Fixed.**
  Confirmed live before the fix: N=2000/E=8000 small-world, Ryzen 9 5900X (12-core), 30+ minutes
  unfinished, Cancel unresponsive - zero `progressCanceled()` checks anywhere in the file (see
  also WS15's cancellation-gaps list). Fixed by enumerating non-adjacent pairs up front and
  processing them in fixed-size batches via `QtConcurrent::blockingMap`, checking
  `progressCanceled()` between batches - Cancel now responds within roughly one batch's
  duration instead of never. `Graph::graphConnectivity()`'s return type changed from a plain
  `int` to `GraphConnectivityResult { status, value }` to distinguish a canceled run (partial,
  upper-bound result) from a completed one. Did not reduce the underlying O(N²) pair count on
  its own - see #281 below for that.

- **#281 — `graphConnectivity()` O(N²) pairwise sweep replaced with Esfahanian-Hakimi (1984).**
  #278 fixed cancellability but not the pair count itself - a full run could still take many
  minutes on a large sparse network. Replaced the naive full-pairwise algorithm (kept as
  `Graph::graphConnectivityNaive()`, a comparative/correctness cross-check, not used by any
  production path) with Esfahanian, A.-H. and Hakimi, S.L. (1984)'s algorithm: fix a
  minimum-degree vertex `v`, test `v` against every other non-adjacent vertex (`k1`), test every
  non-adjacent pair among `v`'s own neighbors against each other (`k2`), answer = `min(k1,k2)` -
  proven exact (not an approximation) by Menger's theorem plus a pigeonhole argument on cut size
  vs. `v`'s degree. O(n + δ²) max-flow calls instead of O(n²), where δ = minimum degree. A
  refinement built on Even & Tarjan (1975)'s max-flow formulation of local vertex connectivity
  (already used via Menger's theorem elsewhere in this file) - both cited in
  `website/.../manual/references.mdx`. Correctness verified: identical results to
  `graphConnectivityNaive()` on all golden fixtures plus 5 hand-picked networks with
  analytically-known κ(G) (a cycle, a tree, disconnected components, a directed strongly-connected
  cycle, complete bipartite K₃,₃ - the last one specifically exercises the `k2` step, since `v`'s
  neighbors sit entirely on the graph's other partition). A new `--verify-naive` CLI flag on
  `--kernel vertex_connectivity --conn-mode global` runs both algorithms and reports any mismatch,
  kept as a standing tool for future verification. Measured: a synthetic N=2000/E=8000
  small-world network that previously hung 30+ minutes now completes in ~9 seconds.

- **#10 — Katz Centrality.** New **Analyze → Centrality → Katz Centrality (KC)**, with full parity
  to the app's other 12 prominence indices: HTML/CSV report, all 4 Layout → By Prominence Index
  variants, Filter Nodes by Centrality, Find Node by index score, prominence distribution chart,
  and a `--katz-alpha` CLI flag under the existing `prominence` kernel with golden baselines in
  `src/tools/baselines/prominence/` (undirected/directed happy paths, an α-boundary rejection case,
  and Krackhardt Kite for non-trivial size). New `src/graph/centrality/graph_centrality_katz.cpp`
  (`Graph::centralityKatz(alpha, considerWeights, inverseWeights, dropIsolates)`), `IndexType::KATZ`,
  `GraphVertex::KC()/SKC()`, and `src/forms/dialogcentralitykatz.{h,cpp,ui}` (asks for `α`; no live
  `1/λ_max` bound shown, since that would require a synchronous `Graph` call from the GUI thread —
  relies on `centralityKatz()`'s post-hoc rejection instead). Since the shared layout-by-prominence
  dispatch has no parameter slot, the 4 layout variants reuse the `α` cached from the last Analyze
  run (`Graph::m_lastKatzAlpha`), with a `QMessageBox` telling the user to run Analyze first if Katz
  hasn't been computed yet this session. Landed `Matrix::powerIteration()`'s `λ_max` output param
  (reused by `centralityEigenvector()` too) as a shared prerequisite. Found and fixed two
  independent pre-existing arg-shift bugs (`centralityInformation`/`centralityEigenvector` missing
  `inverseWeights`) opportunistically while wiring this in, in the CLI kernel and in
  `layoutByProminenceIndex()` respectively — both noted in `CHANGELOG.md`.

- **#39 — Bonacich Power Centrality.** New **Analyze → Centrality → Bonacich Power Centrality
  (BPC)**, reusing Katz's now-proven pattern with the same full parity. Same `(I - xM)⁻¹` shape as
  Katz (`b = α(I - βR)⁻¹ · R · 1`, `R = Aᵀ`, same directional convention as Katz), minus the `- I`
  term and with a second parameter `β` that — unlike Katz's `α` — is allowed to be **negative**,
  flipping whether being connected to well-connected others helps or hurts (per-node scores can
  come out negative, unlike every other measure in the app); only `β` must satisfy
  `|β| < 1/λ_max(A)`, `α` is a free outer scale factor with no bound. New
  `src/graph/centrality/graph_centrality_bonacich.cpp`
  (`Graph::centralityBonacich(alpha, beta, considerWeights, inverseWeights, dropIsolates)`, reusing
  `Matrix::productByVector()` for the extra `R·1` step Katz's own formula didn't need),
  `IndexType::BPC`, `GraphVertex::BPC()/SBPC()`, `src/forms/dialogcentralitybonacich.{h,cpp,ui}`
  (two spin boxes, `β` not clamped to positive), `m_lastBonacichAlpha`/`m_lastBonacichBeta` cache
  for the layout-by-prominence path (mirrors `m_lastKatzAlpha` exactly). 5 new golden baselines
  under `src/tools/baselines/prominence/`, including one deliberately exercising the negative-`β`
  sign-flip on `TinyPath_N3_E2` (node 2 gains sharply while both endpoints go negative) — every
  value hand-verified via independent Gauss-Jordan elimination, same discipline as Katz.
  Guarded the `getProminenceIndexByName()` naming collision flagged during scoping: the new
  `"Bonacich"` check had to go **before** the existing `"Power Centr"` check (confirmed live in
  code — that branch would otherwise shadow it, matching the existing Gil-Schmidt `PC`).
  Also renumbered `IndexType` (`KATZ = 10, BPC = 11`, then `DP/PRP/PP/CLC = 12..15`, previously
  `KATZ/BPC = 14/15` at the very end): the Analyze menu already grouped Katz with the other
  centrality measures, but the Prominence dropdown and Layout-by-Index combo are built from
  `prominenceIndexList`, whose order is positionally tied to this enum, so Katz was visually
  landing after the Prestige entries there — inconsistent with the menu. No enum value is
  persisted anywhere, so this was safe to renumber mid-series.

- **#258 — Community detection by modularity (Louvain), and node coloring by community.** New
  `src/graph/clustering/graph_community_louvain.cpp`: `Graph::graphCommunitiesLouvain(considerWeights,
  resolution)` and `Graph::graphModularity(partition, considerWeights, resolution)`. Directed networks
  are read as undirected with the weights of both directions added; a negative weight is refused.
  Actors are visited in vertex order and ties in gain are broken by the lowest community id, so a run
  is deterministic; a community that is not connected is split at the end. Surfaces: Analyze >
  Communities and Subgroups > Community Detection (Louvain) (dialog with the resolution, tie weights and
  an opt-in `community` node attribute; `Graph::writeCommunities()`, HTML and CSV), Layout > Node Color
  by Community (`Graph::layoutCommunityColors()`), script commands `report-communities` and
  `layout-community-color`, and the `community` kernel of `socnetv-cli` (schema 13, 17 baselines under
  `src/tools/baselines/community/`). Expected values were checked outside SocNetV: the modularity of
  every case against an independent modularity computation to 1e-9; the quality within the range of
  repeated runs of another Louvain implementation; the optimum by exhaustive enumeration on networks of
  10 actors or fewer; and the exact partition against a from-scratch implementation of the same
  published procedure on 22 cases. Modularity of the shipped data sets: football 0.6046, dolphins
  0.5233, books about US politics 0.5205, Les Miserables 0.5555 (0.5654 weighted), network scientists
  0.9597, power grid 0.9357. Not done: other methods (Leiden, Girvan-Newman, Clauset-Newman-Moore,
  see #5), overlapping communities, and a signed-network modularity.

## What Remains Open

### Centrality — `src/graph/centrality/`

- **#134 — Alternate Centrality Measures Meta-List.** Not a single algorithm — a running collection
  of centrality-measure ideas (cross-references #10, #39, #108, and external references like
  `centiserve`/`netrankr`/`CINNA`). Treat as a backlog-within-a-backlog: triage individual measures
  out of it into their own issues as they're actually prioritized, rather than implementing "the
  meta-list" as one deliverable.

### Cohesion — `src/graph/cohesion/`

- **#3 — Cohesive subgroups identification.** n-cliques, n-clans/n-clubs, k-plexes, matrix
  permutation approaches. Four distinct methods bundled in one issue — likely worth splitting into
  separate issues once one is actually scoped, since they're independent algorithms with different
  complexity profiles (clique-family enumeration is combinatorially expensive at scale).
- **(not yet filed) Maximum clique and size-bounded clique search.** Today's only clique routine is
  `Graph::graphCliques()`, Bron–Kerbosch with Tomita pivoting: it enumerates **every maximal
  clique**. That is the right tool for the census, but it cannot answer the following without
  enumerating everything first, which is exponentially expensive on dense networks:
  - the **clique number ω(G)** and one/all **maximum** cliques (today only derivable as
    `max_clique_size` from a full census);
  - "does a clique of size ≥ k exist?" and "list all cliques of size k" (size-bounded queries);
  - (later, optional) **vertex-weighted** maximum clique — maximum total node weight, node weights
    taken from a numeric node attribute. Edge weights stay out of scope, consistent with the census.

  Maximal-clique enumeration and maximum-clique search are different problems: the first is
  output-sensitive, the second prunes with a bound. Do **not** replace or extend `graphCliques()`
  to cover this; add a separate routine.

  **Plan (not approved, nothing implemented):**
  1. **Compute slice** `src/graph/cohesion/graph_cliques_max.cpp` (QtCore only, no UI). Exact
     branch-and-bound with a greedy-colouring upper bound (Tomita–Seki MCQ / San Segundo BBMC
     family; Östergård 2002 is the alternative ordering-based bound). Dense bitset adjacency
     (`std::vector<quint64>` rows) built once from the same mutual-tie adjacency the census uses
     (`reciprocalNeighborhoodList()`, active relation, self-loops ignored), so both routines agree
     on what "adjacent" means. Initial order: degeneracy order. No recursion state on `Graph`
     (unlike `csRecDepth`/`neighboursHash` in the census): scratch lives in a local struct, in the
     same spirit as `PerSourceScratch`. Cancellation polled every N nodes of the search, not only
     at the top level (see #310 for the same weakness in the census).
  2. **API.** `Graph::graphCliqueNumber()` plus `Graph::graphMaximumCliques(bool findAll)` returning
     `QList<QList<int>>` by value (no new side-effect state on `Graph`/`GraphVertex`). Size-bounded
     variants (`minSize`/`maxSize`, existence-only mode) as a second step.
  3. **CLI + goldens.** Extend the existing `cliques` block of the `clustering` kernel (it already
     holds the census: `by_size`, `max_clique_size`, `total_cliques`) with the new routine's
     results (ω, number of maximum cliques, bounded-search counts), compared alongside the
     census-derived values so the golden itself cross-checks the two algorithms. Additive fields
     only, `schema_version` stays 6, affected baselines regenerated in the same commit (the
     precedent is `913fe891`, which added `graph.symmetric` to every kernel). Bounded-search
     queries need a parameter, so the kernel gains a small option for k. No new kernel family.
  4. **GUI.** Analyze → Cohesion entry: HTML report (ω, number of maximum cliques, member lists),
     dispatched via `MainWindow::runGraphOperationAsync()`. Optional: select a maximum clique's
     nodes on the canvas.
  5. **Verification (WS6.8/6.9 discipline, standing rule).**
     - Free internal cross-check: on every dataset in `src/data/`, ω must equal the existing
       census's `max_clique_size`, and the count of maximum cliques must equal the census's count
       at that size. Two unrelated algorithms agreeing is strong evidence for both.
     - Independent outside check: ω and the maximum-clique count on the shipped datasets, plus
       random graphs across a density sweep, compared against an exact maximum-clique solver run
       **outside SocNetV**, and against a from-scratch standalone reimplementation as a second
       method if any result is surprising.
     - Benchmark: dense random graphs where census-then-max is slow, to confirm the bound actually
       pays off (verify live, do not assert).
  6. **Defer** vertex-weighted maximum clique until 1–5 land; it reuses the same search with a
     weighted bound.

  **Out of scope here:** n-cliques/n-clans/k-plexes (bundled under #3 above — different
  relaxations, not the strict clique), and fixes to the existing census (tracked in #310).
- **(not yet filed) Color nodes by strongly connected component.** Extends the existing weak-only
  "Layout → Node Color by Connected Component" action to offer strong too. Tarjan's algorithm
  (`graphStronglyConnectedComponents()`) already computes per-vertex SCC membership as a side
  effect of finding the components — it's just discarded today (only the count is kept; see the
  function's own doc comment in `graph_distance_facade.cpp`). Needs an
  `m_vertexStrongComponentId` cache mirroring the existing weak one, plus UI wiring.
- **(not yet filed) Articulation points (cut vertices).** Nodes whose individual removal
  disconnects the graph — the classic, most intuitive answer to "which single nodes are critical
  for connectivity." Standard DFS/low-link algorithm, a close cousin of Tarjan's SCC (same
  underlying technique as bridge-finding) but a distinct computation — doesn't need vertex
  connectivity or max-flow at all, runs once over the whole graph. Not built yet.
- **(not yet filed) Minimum vertex cut for the weakest pair.** `graphConnectivity()` already runs
  max-flow internally to compute κ(G) — the actual separating node set is recoverable via standard
  max-flow/min-cut extraction (a BFS over the residual graph once the flow saturates), not a
  guess. Needs `graphConnectivity()` to remember which pair achieved the minimum (currently only
  the value is tracked), then re-run local flow for that pair with cut extraction. **Caveat, worth
  surfacing to the user in the UI**: minimum vertex cuts aren't always unique — a symmetric graph
  (e.g. the Petersen graph) can have several different node sets of the same minimum size
  separating the same pair, and the algorithm will deterministically return one of them, not
  necessarily "the" canonical one a human would pick.

### Clustering — `src/graph/clustering/`

- **#5 — More clustering/community-detection algorithms**: Girvan-Newman, Clauset-Newman-Moore,
  Wakita-Tsurumi. SocNetV currently only has HCA (Hierarchical Clustering Analysis). **Cross-reference:**
  #258 (Louvain and node coloring by community) has shipped and holds the shared engine
  (`graphCommunitiesLouvain()`); new methods should reuse its `community` result members, the
  report and the coloring rather than add a parallel path.
- **(not yet filed) Weighted local Clustering Coefficient.** Found as a documentation gap during
  WS6.8's independent-verification pass (2026-09-23): `clusteringCoefficientLocal()` is, by design,
  the classic unweighted Watts-Strogatz measure (and its directed union-neighborhood extension) —
  `considerWeights` only ever excludes zero-weight edges from the neighborhood, it never changes the
  formula to account for tie *strength*. That's not a bug (the current formula is a real, correctly
  implemented, textbook definition), but it means a weighted variant (e.g. Barrat et al. 2004 or
  Onnela et al. 2005, both incorporating edge weight into triangle strength) is simply not available
  today, even though the app already accepts weighted networks everywhere else. Scope: pick one
  weighted formula (Barrat's arithmetic-mean-of-weight-ratios approach is the more commonly cited of
  the two, and generalizes to directed the same way the current unweighted formula does), add it as
  a distinct output alongside the existing CLC (not a silent formula swap under the same field name,
  since that would break every existing golden baseline's meaning), with its own golden coverage
  independently verified against ground truth per WS6.8's standing rule before landing.

### Signed Networks — cross-cutting (`src/engine/`, `src/graph/centrality/`)

- **#277 — Negative edge weights silently corrupt distance-based centralities.** Moved to
  **WS18** (`roadmap_ws18_signed_network_analysis.md`) as that workstream's P1 — #277's guard scope
  (reject/warn Dijkstra-derived measures on negative weights, instead of silently misapplying) is
  unchanged, but the full signed-network picture (Bellman-Ford shortest paths, PN centrality,
  structural balance on triads) grew large enough to warrant its own workstream rather than staying
  a single WS11 bullet. **WS18 P0-P3 shipped in v3.8** (parser support, the negative-weight guard,
  Bellman-Ford/Johnson's-algorithm negative-weight-safe distances, Signed Degree/PN centrality);
  **P4 (structural balance triad classification, with GUI wiring) is implemented on develop**,
  pending the 3.9 release. #304 (clusterizable / two-faction test, WS18's strong-theorem
  follow-on) is scoped, in progress. See WS18 for the complete design and phase breakdown.
- **Frustration index** (candidate, not filed/scoped) — given an imperfectly-balanced signed
  network, the minimum number of ties that would need to be flipped/removed to make it fully
  balanced. Distinct from #304's clusterizability check: that's a polynomial-time yes/no question
  (BFS/2-coloring, O(V+E)); this is NP-hard, needing an LP/ILP solver rather than a graph walk -
  a genuinely different algorithm class, not a bigger version of #304. Natural WS11-style
  algorithm addition once someone wants it; references #304 for the underlying theory.

### Similarity / Structural Equivalence — `src/graph/similarity/`

- **#181 — Structural equivalence analysis**: Multidimensional Scaling (MDS), blockmodelling,
  CONCOR (convergent correlations). Standard SNA structural-equivalence toolkit; SocNetV currently
  has pairwise similarity measures (matching, Pearson) but not these three.

## Work Rules

- Same discipline as every other workstream: `./scripts/run_golden_compares.sh` clean before any
  commit, new golden baselines added for each new computation.
- Each algorithm gets its own issue once actually scoped (several of the issues above bundle
  multiple distinct methods) — don't implement "the issue," implement one algorithm at a time.
- New algorithm slices stay QtCore-only per the `src/graph/` boundary rule; UI/reporting hooks live
  in `src/graph/ui/` and `src/graph/reporting/`, matching the existing pattern for every other
  analysis in the app.
- Every centrality/prestige doc comment pairs its technical `@brief` with a fixed shape —
  **Meaning**, **When to use**, **Compare to** (nearby/confusable measures), then **Math** — per
  `docs/README_DEVELOPER_NOTES.md`'s Doc-Comment Convention section. Already retrofitted onto every
  existing measure (DC, CC, IRCC, BC, SC, EC, PC, IC, EVC, DP, PRP, PP, CLC); Katz/Bonacich's own
  doc comments follow the same shape from the start.
