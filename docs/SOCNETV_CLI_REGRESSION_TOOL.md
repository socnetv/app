# SocNetV CLI Regression Tool

`socnetv-cli` is a headless regression tool for verifying algorithmic correctness during development and refactoring of SocNetV.

It provides deterministic execution of compute kernels without loading any UI components, and is the backbone of the WS6 regression harness.

See also: [`ARCHITECTURAL_REFACTORING_ROADMAP.md`](ARCHITECTURAL_REFACTORING_ROADMAP.md)

---

# Purpose

The CLI enables:

* Headless dataset loading (no MainWindow / GraphicsWidget)
* Deterministic kernel execution
* Golden-output JSON generation
* Strict regression comparison against committed baselines
* Performance benchmarking (`distance` and `prominence` kernels)
* CI integration (fail-fast on mismatch)

This ensures refactors preserve:

* numeric results
* connectivity bookkeeping
* centrality vectors
* prestige vectors
* directed/weighted semantics
* matrix-based computations (walks, reachability)

---

# Architecture

The CLI is modular.

* `socnetv_cli.cpp` → façade (argument parsing, dispatch)
* `cli/cli_common.cpp` → shared utilities
* `cli/kernels/kernel_distance_v1.cpp`
* `cli/kernels/kernel_reachability_v2.cpp`
* `cli/kernels/kernel_walks_v3.cpp`
* `cli/kernels/kernel_prominence_v4.cpp`
* `cli/kernels/kernel_io_roundtrip_v5.cpp`
* `cli/kernels/kernel_clustering_v6.cpp`
* `cli/kernels/kernel_connectivity_v7.cpp`
* `cli/kernels/kernel_matrix_v8.cpp`
* `cli/kernels/kernel_vertex_connectivity_v9.cpp`
* `cli/kernels/kernel_signed_v10.cpp`
* `cli/kernels/kernel_gdelt_v11.cpp`

Each kernel owns:

* Its execution logic
* Its JSON schema builder
* Its comparison routine

The CLI is a safety harness, not a new analytics engine.

---

# Design Principles

* No UI involvement
* No graphics dependency
* Deterministic vertex ordering
* Deterministic float formatting (floats serialized as strings)
* Schema isolation per algorithm family
* Zero silent semantic modification of Graph

Each kernel has its own schema; its number (v1, v2, ...) is the order in which the kernels were
added.

A schema may change (fields added or changed). When it does, the affected baselines are
regenerated in the same commit and the diff is reviewed — see
[`BASELINES__README.md`](../src/tools/baselines/BASELINES__README.md).

---

# Build

The tool is built as:

```
socnetv-cli
```

It is compiled alongside the main application via CMake (`BUILD_CLI=ON`).

---

# Kernels and JSON Schemas

Kernels are selected with `--kernel`. See more in 'Basic usage' further below.

---

## Distance / Centrality Kernel

* Kernel: `distance` (default)
* JSON schema: `schema_version = 1`

Protects:

* DistanceEngine
* Geodesic-based centralities
* Connectivity semantics

Defaults are:

```
-c 1
-w 0
-x 1
-k 0
```

---

## Reachability Kernel

* Kernel: `reachability`
* JSON schema: `schema_version = 2`

Reachability semantics:

* R(i,j) = 1 if geodesic distance is finite
* R(i,j) = 0 otherwise
* Diagonal convention: **R(i,i) = 1**

Derived from the distance kernel.

Constraints:

* `--centralities` not applicable
* Must use `-c 0`
* `--bench` not supported

---

## Walks Matrix Kernel

* Kernel: `walks_matrix`
* JSON schema: `schema_version = 3`
* Required option: `--walks-length K`

Computes:

```
XM = A^K
```

Each element:

```
XM(i,j) = number of walks of exact length K from i to j
```

Output includes:

* `walks.nodes`
* `walks.matrix`
* `walks.length`
* `walks.total_walks`

---

## Prominence Kernel

* Kernel: `prominence`
* JSON schema: `schema_version = 4`

Protects all node-level prominence indices.

### Centrality

* DC / SDC
* signedDegreePos / signedDegreeNeg / signedDegreeRatio / signedDegreeNet (WS18 P3 - out-degree
  split by tie sign; always computed, not gated behind a flag like Katz/Bonacich, since it has no
  user-supplied parameter. No standardized/graph-wide statistics, unlike DC/SDC.)
* CC / SCC (classic closeness)
* IRCC / SIRCC (influence-range closeness)
* BC / SBC
* SC / SSC
* PC / SPC
* IC / SIC
* EVC / SEVC
* KC / SKC (Katz) — **optional**: only computed/present when `--katz-alpha` is given (`>= 0`);
  echoed via `run.katzEnabled` and `run.katzAlpha`
* BPC / SBPC (Bonacich Power Centrality) — **optional**: only computed/present when
  `--bonacich-alpha` is given (`>= 0`); echoed via `run.bonacichEnabled`, `run.bonacichAlpha`,
  `run.bonacichBeta`
* PN (PN Centrality, WS18 P3, Everett & Borgatti 2014) — **optional**: only computed/present
  when `--pn-mode` is `all`/`out`/`in` (not the default `off`); echoed via `run.pnEnabled` and
  `run.pnMode`. `all` is undirected-only, `out`/`in` are directed-only — the wrong mode for the
  loaded network's directedness refuses cleanly (PN comes back 0 for every node) rather than
  computing something wrong. Strictly binary (tie sign only, magnitude discarded) — no
  `considerWeights`/`inverseWeights` choice, unlike every other measure here. No standardized
  variant.
* eccentricity (+ eccentricity_inf)

### Prestige

* DP / SDP (degree prestige)
* PP / SPP (proximity prestige)
* PRP / SPRP (PageRank)

### Metrics (graph-level, not per-node)

* `metrics.density`
* `metrics.spectralRadius` — `Graph::estimateSpectralRadius()` on the adjacency matrix; see
  `Matrix::spectralRadiusExact()`'s own doc comment for what this actually returns (only exact/
  meaningful on a non-negative matrix - the Matrix Kernel's own `spectral_radius` block covers the
  signed/Gerschgorin-bound case directly, this kernel doesn't dispatch between the two)

Characteristics:

* Deterministic vertex ordering
* Deterministic float serialization
* Strict per-field comparison
* No UI involvement

This kernel combines:

* DistanceEngine-based indices
* Standalone centrality functions
* Prestige functions

---

## IO Roundtrip Kernel

* Kernel: `io_roundtrip`
* JSON schema: `schema_version = 5`

Purpose:
* Protects IO + parser correctness during refactors by enforcing a strict **load → (optional export) → reload** contract.
* Verifies canonical graph signatures rather than trusting parser counters.
* Supports **multi-relational** graphs via a per-relation bundle comparison.

Workflow:
1) Load input dataset (any supported format).
2) Attempt to export in the same format (only when export is supported for that file type).
3) Reload exported file.
4) Compare canonical signatures between original load and roundtrip reload:
   * Single relation: compares the single signature.
   * Multi-relational: compares a per-relation signature bundle (relation names + per-relation counts/signatures).

Export support:
* Two of the nine importable formats don't export yet — GML and TWOMODE (`Graph::saveToFile()`
  falls through to its `default:` case for both; see `m_graphFileFormatExportSupported` in
  `graph.cpp`). Every other format (GraphML, Pajek, Adjacency, GraphViz DOT, UCINET DL, both Edge
  List variants) does export and is exercised by this kernel's full roundtrip.
  For the two unsupported formats, the kernel reports a stable "skipped export" outcome and still
  emits v5 JSON.

Key output fields (v5):
* `KERNEL_DESC` — describes the kernel contract
* `RELATIONS` — number of relations in the loaded graph
* `SYMMETRIC` — 0/1 (important because some formats default to DIRECTED but are symmetric)
* `ROUNDTRIP_EQUIV` — 0/1 if roundtrip was performed
* `ROUNDTRIP_SKIPPED` — string reason when export is not supported (performed=false)

Comparison:
* `compareGoldenV5Io()` enforces stable behavior for:
  * performed vs skipped export
  * per-relation bundle structure and signatures
  * canonical counts derived from the Graph (ties_graph) and derived links_sna
  * relation-name normalization (no double quoting, etc.)

---

## Clustering Kernel

* Kernel: `clustering`
* JSON schema: `schema_version = 6`

Protects:

* local clustering coefficient (CLC) per node
* network average clustering coefficient
* triad census (16 MAN classes)
* maximal clique counts by size

Characteristics:

* deterministic vertex ordering
* deterministic float serialization
* strict per-field comparison
* no UI involvement

This kernel combines:

* `Graph::clusteringCoefficient(false)`
* `Graph::graphTriadCensus()`
* `Graph::graphCliques(QSet<int>(), QSet<int>(), QSet<int>())`

Notes:

* `-c` is not applicable
* `--bench` not supported
* `-w/-x` are still encoded in baselines for consistency, even if the
  current clustering/clique routines are not weight-driven in the same
  way as distance-based kernels

---

## Connectivity Kernel

* Kernel: `connectivity`
* JSON schema: `schema_version = 7`

Protects:

* weakly or strongly connected component count
* per-node component ID assignment (weak mode only)
* connected/disconnected determination

Connectivity semantics:

| Graph type | Method | Connected when |
|------------|--------|----------------|
| Undirected | standard BFS | 1 component |
| Directed, `--connectivity-type weak` (default) | BFS treating all arcs as undirected | 1 weak component |
| Directed, `--connectivity-type strong` | Tarjan's SCC algorithm, respecting arc direction | 1 strong component |

Weak connectivity answers "how many disconnected islands exist?", ignoring arc direction. Strong
connectivity answers "can every node reach every other node via directed paths?" — a strictly
finer partition (a directed path a→b→c is one weak component but three strong components, since
`c` cannot reach `a`). `--connectivity-type` is ignored on undirected graphs, where the two notions
coincide.

Output fields:

* `connectivity.component_count` — number of components
* `connectivity.connected` — true if component_count == 1
* `connectivity.type` — `"connected"` (undirected), `"weak"`, or `"strong"` (directed)
* `per_node[].component_id` — 1-based component assignment per vertex, **weak mode only** (strong
  mode reports a count, not per-vertex membership — `Graph::graphStronglyConnectedComponents()`
  doesn't track it, see the function's own doc comment in `graph_distance_facade.cpp`)

Characteristics:

* deterministic vertex ordering
* topology-only (no weights, no centralities)
* no UI involvement

Notes:

* `-c`, `-w`, `-x`, `-k` are not applicable
* `--bench` not supported
* `--connectivity-type weak|strong` (default `weak`); only meaningful on directed graphs
* Component IDs are 1-based and assigned in BFS discovery order

---

## Matrix Kernel

* Kernel: `matrix`
* JSON schema: `schema_version = 8`

Protects raw contents of every `Matrix`-producing `Graph` operation — direct coverage of
`Matrix::item()`/`setItem()` indexing, independent of whatever downstream result (centrality score,
distance value, clique count) happens to read that matrix. See WS6.7 in
`roadmap_ws6_testing_ci_regression.md` for the motivating gap and how the dump-mode split below was
decided.

Nine categories dumped:

* adjacency (`AM`)
* adjacency inverse (`invAM`) — plus `invertible` (bool)
* distances (`DM`)
* shortest paths
* similarity (`SCM`) — measure selectable via `--similarity-measure
  simple_matching|jaccard|pearson` (default `simple_matching`, unchanged from before); the chosen
  measure is echoed in `matrices.similarity.metric`. Added for #279 (NaN from divide-by-zero on
  Jaccard/Simple-Matching's `ties==0` and Pearson's `N-2<=0`/`M-4<=0` degenerate sample) so each
  measure's guarded path has its own golden coverage — see the `TinyArc_Dir_N2_E1` baselines below.
* dissimilarity — measure selectable via `--dissimilarity-measure
  euclidean|manhattan|jaccard|hamming|chebyshev` (default `euclidean`); always runs on the
  adjacency matrix (a numeric-distance measure, not a binary-match one, so no separate "input"
  mode like similarity's). Chosen measure echoed in `matrices.dissimilarity.metric`.
* reachability (`XRM`)
* walks, fixed length (`XM`)
* total walks (`XSM`) — **skipped above N=50** (`kTotalWalksSkipThreshold`, `kernel_matrix_v8.cpp`);
  summing matrix powers up to N-1 measured ~9.2 minutes at N=500, so this category simply isn't
  emitted on larger fixtures rather than making every run pay that cost
* clique co-membership (`CLQM`) — no size gate, stays cheap (single-digit ms) even at N=500

Plus one scalar block, not a full matrix dump: `matrices.spectral_radius`, computed on `AM` right
after it's built (WS18 P3 prep) —

* `has_negative_entry` (bool) — `Matrix::hasNegativeEntry()` on `AM`
* `bound` — `Matrix::spectralRadiusBound()` (Gerschgorin's theorem), a safe upper bound on the
  spectral radius; always computed, works on any matrix, signed included
* `exact` — `Matrix::spectralRadiusExact()` (power iteration), the true dominant eigenvalue; only
  present/computed when `has_negative_entry` is false, since it relies on Perron-Frobenius and is
  not meaningful on a signed matrix (see that method's own doc comment for why: complex or
  magnitude-tied eigenvalues become possible). A baseline with a negative-weight fixture
  (`Signed_Dir_N4_NoCycle`) exists specifically so `has_negative_entry: true` and the omitted
  `exact` field both get regression coverage, not just the always-false/always-present case every
  other fixture here exercises.

Output fields:

* `matrices.adjacency`, `matrices.distances`, `matrices.reachability`, etc. — one object per
  category, `null`/omitted for `total_walks` above the size threshold
* `matrices.adjacency_inverse.invertible` — bool; `false` for a singular matrix (see #269)
* Each matrix object: `dump_mode` (`"full"` or `"summary"`), `rows`, `cols`, and either `data` (the
  full grid, small fixtures only) or `row_sums`/`col_sums`/`trace`/`sample_cells` (large fixtures)

Characteristics:

* deterministic vertex ordering
* dump mode is size-dependent, not a flag — decided internally per fixture

Notes:

* `-w`, `-x`, `-k` control whether weights/isolate-dropping factor into the underlying computations
  before matrices are dumped. `-c` must be `0` — matrix categories don't involve centralities, and
  the kernel rejects a truthy value outright (default is `1`, so pass `-c 0` explicitly).
* `--bench` not supported

---

## Vertex Connectivity Kernel

* Kernel: `vertex_connectivity`
* JSON schema: `schema_version = 9`

Protects local (Menger's theorem / vertex-split max-flow) and global (pairwise-minimum) vertex
connectivity — see #7 and `roadmap_ws11_algorithm_additions.md` for the algorithm design.

Two modes, via `--conn-mode`:

* `local` — kappa(s,t) between `--conn-source S` and `--conn-target T` (both required)
* `global` (default) — kappa(G), the whole network's vertex connectivity

Connectivity semantics — same weak/strong split as the Connectivity Kernel above, via
`--connectivity-type weak|strong` (default `weak`, ignored on undirected graphs):

| Mode | Directed, weak | Directed, strong |
|------|-----------------|-------------------|
| local | undirected adjacency (edges treated as bidirectional) | respects arc direction — kappa(s,t) can differ from kappa(t,s) |
| global | minimum over unordered non-adjacent pairs | minimum over ordered non-adjacent pairs |

Output fields:

* `mode` — `"local"` or `"global"`
* `connectivity_type` — `"weak"`, `"strong"`, or `"undirected"`
* `local.source`, `local.target`, `local.status`, `local.value` (mode `local` only) — `status` is
  one of `"ok"` (`value` holds kappa(s,t), 0 means unreachable — a normal, valid answer), `"adjacent"`
  (s,t are directly connected — no finite cut exists, Menger's theorem requires non-adjacency,
  `value` is omitted), or `"invalid"` (nonexistent or equal source/target, `value` omitted)
* `global.value` (mode `global` only) — kappa(G); 0 means the network is already disconnected

Characteristics:

* deterministic vertex ordering
* topology-only (no weights, no centralities)
* no UI involvement
* global mode is O(n²) local-connectivity computations in the worst case — fine for the small/toy
  baseline fixtures used here, not something to run against large benchmark datasets

Notes:

* `-c`, `-w`, `-x`, `-k` are not applicable
* `--bench` not supported
* `--conn-source`/`--conn-target` are required for `--conn-mode local`, ignored for `global`
* The `status`/`value` split (rather than a single int with a sentinel like `-1`) is deliberate —
  see #271, a real bug this session caused by exactly that pattern (a sentinel silently misused as
  a bool/count)

---

## Community Detection Kernel

* Kernel: `community`
* JSON schema: `schema_version = 13`

Protects `Graph::graphCommunitiesLouvain()` (Louvain modularity optimization, see
`src/graph/clustering/graph_community_louvain.cpp`). The method visits the actors in vertex order
and settles ties by the lowest community number, so the partition is the same on every run and is
compared exactly, member by member, besides the modularity. A community that is not connected is
split into its connected parts. A directed network is read as undirected, adding the weights of the
two directions. A network with a negative weight is refused: the `community` block has
`computed` false and a `refused_reason`, with the same shape otherwise.

The `community` block holds `computed`, `refused_reason`, `count`, `modularity` and `communities`
(the sorted vertex numbers of each community, the communities in the order of their lowest
vertex). `run` holds `considerWeights` and `resolution`. The run prints `COMMUNITY_COMPUTED`,
`COMMUNITY_COUNT` and `COMMUNITY_MODULARITY`.

How the baselines were checked outside SocNetV: the modularity of each partition agrees with an
independent computation to 1e-9, every community is connected, the modularity lies within the range
of 200 runs of another Louvain implementation (which shuffles the actors, so its partitions differ),
the optimum found by trying every partition is reached on the networks of up to 10 actors, and the
exact partition agrees with a separate from-scratch implementation of the same rules, at
resolutions 0.5, 1 and 2. A tie that is listed twice in a directed file keeps the weight of its
first listing, which is what the independent computation was given.

---

## Signed-Network Kernel

* Kernel: `signed`
* JSON schema: `schema_version = 10`

Protects Johnson's-algorithm potentials (`DistanceEngine::bellmanFordPotentials()`) and the
negative-weight-safe distance path (`Graph::graphDistancesGeodesicSigned()`) — see WS18 in
`roadmap_ws18_signed_network_analysis.md` for the algorithm design. Designed to grow: later
signed-network measures on triads/structural balance are expected to add new JSON sections to
this same kernel rather than spawning new ones — PN centrality (WS18 P3) landed in the
`prominence` kernel instead (see its own section below), since it's a per-node centrality score
like every other measure that kernel already covers, not a distance-path or triad-level concern.

Two sections:

* `potentials` — the standalone `bellmanFordPotentials()` probe: per-vertex potential `h(v)` and
  `negative_cycle_detected`, independent of any SSSP run.
* `distances` — BC/CC/`distance_sum`/`eccentricity` per vertex from the real negative-weight-safe
  SSSP path (`graphDistancesGeodesicSigned()`), plus its own `negative_cycle_detected` (should
  always agree with the `potentials` section's, since both run the same underlying algorithm on
  the same graph — reported separately because they come from two different calls).

On a negative cycle, per-vertex values in both sections are not meaningful (h(v) left incomplete,
BC/CC/etc. left at 0) — the JSON shape stays uniform either way, but callers must check
`negative_cycle_detected` before trusting any value.

Characteristics:

* deterministic vertex ordering
* always considers weights (there is no unweighted variant of this path — a caller wanting plain
  BFS distances should use the `distance` kernel instead)
* no UI involvement

Notes:

* `-w`/`-x` control `inverseWeights`; `-c`/`-k` are not applicable (centralities are always
  computed, drop-isolates is not currently exposed)
* `--bench` not supported

---

## Format Detection Kernel

* Kernel: `format_detect`
* JSON schema: `schema = 12`

Protects the file format detection (WS8 W8.7): which format, encoding, delimiter and line ending a
file has, from its first 64 KB and its name. The manifest lists the true format of each of the 85
files in `src/data/` (79 networks, 6 GDELT files), and the other formats whose parsers also load the
file; `scripts/format_detect_loads_as.py` writes and checks it by loading every file with every `-f`.

Sections:

* `manifest` — the result for each manifest file. A file passes when its format is the top candidate
  (for a file other parsers also accept, at least one of the candidates).
* `bytes` — byte-level cases built in memory: byte order marks (UTF-8, UTF-16, UTF-32), UTF-16 without
  one, invalid UTF-8, a sample cut inside a character, zip, gzip, bzip2, xz, 7-zip, zstd, PDF, PNG,
  JPEG, GIF, SQLite, OLE2, ELF, Mach-O and Windows executables, binary data, and the line endings.
* `text` — text-level cases: every signature (GraphML, Pajek, UCINET DL, GML, GraphViz, GDELT; GEXF,
  GDF, VNA, JSON and other XML as unsupported), delimiters, matrix shapes, the edge lists, header rows,
  empty fields, prose, a name that disagrees with the content.
* `variants` — every manifest file with a UTF-8 byte order mark, as UTF-16 and UTF-32, with CRLF and
  CR line endings, and under other extensions; the format must not change (for the numeric formats
  it must stay among the candidates).
* `sweep` — every prefix of every file (each length below 256, then every 97th) and 800 random
  buffers from a fixed seed; each is detected twice and the two results must be identical.

Any failed case makes the exit status 1, with or without a baseline. `--compare-json` compares the
whole result, so a change in ranking or notes shows up even if every case still passes.

Cross-checks in `run_golden_compares.sh`: `scripts/format_detect_loads_as.py --check` (the labels
load), and `scripts/format_detect_independent.py`, a classifier written in Python that shares no code
with SocNetV and must agree with the labels, the kernel's top candidate for each file, and
`--detect-format` on the variants.

Update the baseline with `./scripts/run_golden_compares.sh --update` after a deliberate change to the
rules, and review the diff.

---

## GDELT Kernel

* Kernel: `gdelt`
* JSON schema: `schema_version = 11`

Protects the GDELT import (WS20): the co-mention network built from a Global Knowledge Graph
file (`-f 10`, the unzipped `.gkg.csv` or the `.zip` as published), the actor network built from an
Event Database file (`-f 11`, `.export.CSV` or its `.zip`), and the zip reader. Requires `-f 10`
or `-f 11`; any other format exits with code 2. The sections below describe `-f 10`; `-f 11` is
described after them.

Sections:

* `network_name` — the name the loaded network got: the entity type, the time window when every
  file is named like a GDELT slot file, how many files could not be read, and the citation.
* `options` — entity type, minimum tie weight and article cap the run used; `files` (with
  `--gdelt-add-file`) and `color_by_tone` appear only when set.
* `stats` — row statistics of the build: well-formed rows, short rows skipped, duplicate
  articles (same document URL), articles with too few entities, oversized articles, articles
  used, used articles without a usable tone, entity pairs before the weight filter.
* `network` — nodes (`id`, `label`, `articles`) and ties (`u`, `v`, `weight`, `avg_tone` read from
  the u→v arc, `avg_tone_rev` read from the v→u arc), as the loaded `Graph` holds them.
* `consistency` — `builder_matches_graph`, true when `CoMentionBuilder`, run again on the same
  bytes, gives the same network as the loaded graph. A false value makes the run exit 1.
* `slots` — present with `--gdelt-slots START,COUNT`: the file names of both feeds for COUNT
  consecutive 15-minute slots (START is floored to its slot), the window text and the first URL.
* `index_files` — present with `--gdelt-index-dir <dir>`: for every `*.txt` there, the newest
  slot of each feed as `lastupdate.txt` lists it.
* `zip_fixtures` — present with `--gdelt-zip-dir <dir>`: for every `*.zip` in the directory, in
  name order, the `GdeltZip::Status` name, and for a readable archive the entry name, size and
  SHA-256 of the data. Error texts are not recorded (they come from the zip library).

Every field is an integer or a string and compares exactly; `avg_tone` is written with 3 decimals
by the parser. With `--gdelt-color-by-tone`, each tie that has a tone also records `color` and
`color_rev`.

With several files (`--gdelt-add-file`, repeatable) an article seen in an earlier file is counted
once: the first row read for a document URL wins, so two different rows sharing a URL give a
result that depends on file order. A file that cannot be read is skipped and counted in the
network name; the load fails only if no file could be read.

Fixtures: `src/data/GDELT_GKG_Synthetic.gkg.csv` (a duplicate URL, a single-entity article, a
repeated name, a name containing a comma, an oversized article, a short row, CRLF line ends,
empty and non-numeric tones) and the archives in `src/data/gdelt_zip/`, regenerated by
`scripts/make_gdelt_zip_fixtures.py`, which also writes the two overlapping part files
(`GDELT_GKG_Synthetic_part1/2.gkg.csv`) and the slot-named zips in `src/data/gdelt_slots/`; index
fixtures for the slot parsing are in `src/data/gdelt_feed/`. The `.zip` fixtures cover valid, truncated, bad CRC, two
entries, a directory only, encrypted flag, declared size above the cap, and not an archive.

### Event networks (`-f 11`)

The same section names, with these differences:

* `options` — `actors` (`full` or `country`), `weight` (`events` or `goldstein`), `event_class`
  (`all`, `cooperation`, `conflict`), `root_only`, `min_weight`, `directed`; `files` and
  `color_by_goldstein` appear only when set.
* `stats` — rows, short rows skipped, duplicate events (same GlobalEventID), events filtered out by
  class or root-only, events missing an actor, events with the same actor on both sides, events
  used, ties before the minimum filter, and events without a usable Goldstein score, tone or mention
  count.
* `network` — nodes (`id`, `label`, `events`, `name`, `country`, `type`) and ties (`u`, `v`,
  `weight`, `events`, `mentions`, `avg_goldstein`, `avg_tone`); an undirected tie has `u` < `v` and
  carries `reverse_same`. With `--gdelt-color-by-goldstein` each tie with a nonzero weight also
  records `color`.
* `consistency` — `builder_matches_graph`, as for `-f 10`.

Rules the baselines pin: an event whose GlobalEventID was seen in an earlier file counts once; a
tie's weight is the event count or the mean Goldstein score; the undirected option merges the two
directions (events summed, means over all events); in country mode events without an actor country
are dropped; nodes are ordered by event count (descending), then code. Ties whose weight is exactly
0 (a mean Goldstein score of 0) are kept: for `-f 11` the CLI turns on "show zero-weight edges", the
GUI default.

Fixtures: `src/data/GDELT_Events_Synthetic.export.CSV` (21 lines: 20 well-formed rows and one short line; both directions between the same actors, the same pair under different codes, actors without a country, a mean Goldstein of exactly 0, a missing actor, the same actor on both sides, a repeated GlobalEventID, non-numeric Goldstein/tone/NumMentions values, root and non-root events, all four quad classes, a code with several names), the two overlapping parts `..._part1/2.export.CSV`, and
the slot-named zips `src/data/gdelt_event_slots/`, all written by
`scripts/make_gdelt_events_fixtures.py`. 15 baselines
(`GDELT_Events_Synthetic__GDELT__V11__FT11__<case>.json`) cover the default, Goldstein weight,
country level, undirected, cooperation, conflict, root only, minimum weight, coloring, combinations,
the two parts in both orders, an unreadable file, and a two-slot window.

Verification: every baseline was recomputed by a separate script that reads the raw event file and
shares no code with SocNetV, and the same script matched a real 15-minute event file (939 events) in
seven option combinations. Negative controls (no event-ID de-duplication, quad class 3 counted as
cooperation, undirected merge off) each made the golden run fail.

Options for `-f 11`:

* `--gdelt-actors full|country`, `--gdelt-weight events|goldstein`
* `--gdelt-event-class all|cooperation|conflict`, `--gdelt-root-only`
* `--gdelt-undirected`, `--gdelt-color-by-goldstein`
* `--gdelt-min-weight N` and `--gdelt-add-file PATH` as for `-f 10`

Allowed:

* `--gdelt-entity persons|organizations|themes|locations`
* `--gdelt-min-weight N`, `--gdelt-max-entities N` (0 = no limit)
* `--gdelt-zip-dir DIR`, `--gdelt-slots START,COUNT`, `--gdelt-index-dir DIR`
* `--gdelt-add-file PATH` (repeatable), `--gdelt-color-by-tone`
* `--dump-json`, `--compare-json`

Not applicable: `-c`, `-w`, `-x`, `-k`, `--bench`.

Example:

```bash
./build/socnetv-cli --kernel gdelt -i src/data/GDELT_GKG_Synthetic.gkg.csv -f 10 \
  --gdelt-zip-dir src/data/gdelt_zip \
  --compare-json src/tools/baselines/gdelt/GDELT_GKG_Synthetic__GDELT__V11__FT10__persons.json
```

---

# Basic Usage

## Available Parameters

`socnetv-cli` is intentionally small: a **single façade** parses a shared set of options, then dispatches into a selected `--kernel` implementation.

### Global flags

#### `-b` / `--verbose`

Enables `qDebug()`/`qCDebug()` output. Without it, only warnings/criticals reach stderr — the
default for clean regression-script output.

### Input selection

#### `-i <path>` / `--input <path>`

Path to the dataset file to load.

* Required for all kernels unless a kernel explicitly supports synthetic generation (currently: **no**).
* Relative paths are allowed.

Examples:

```bash
-i src/data/SmallWorld_N10_E12.graphml
-i ./mygraph.paj
```

#### `-f <id>` / `--format <id>`

Input file type **ID** (must match SocNetV's internal file-type enum).

Common file types (from `global.h`):

* `1` → GRAPHML
* `2` → PAJEK (.paj / .net)
* `3` → ADJACENCY
* `4` → GRAPHVIZ (DOT)
* `5` → UCINET (DL)
* `6` → GML
* `7` → EDGELIST_WEIGHTED
* `8` → EDGELIST_SIMPLE
* `9` → TWOMODE (**not supported by CLI kernels; do not baseline**)

Notes:

* The CLI is strict: if you pass a mismatched `-f` for the actual file contents, parsing may fail or semantics may differ.
* For IO regression work, treat `-f` as part of the baseline identity.

#### `-d <str>` / `--delim <str>`

Field delimiter of an Adjacency matrix or an Edge List. The names are the ones of the app's
`--delimiter`: `space` (space or tab: runs of whitespace separate the columns), `tab` (one tab per
column; empty fields are kept), `comma`, `semicolon`, `pipe`; any other text is the delimiter itself.
Default is a single space.

#### `-m <0|1>` / `--two-mode <0|1>`

Marks the input as a two-mode (affiliation) network. Default `0`.

#### `-l <0|1>` / `--labels <0|1>`

Tells the Adjacency parser the input file has row/column labels. Default `0`.

---

#### `--check-formats`

Self-check of the file format registry (`src/graph/io/format_registry.*`, WS8). Runs no kernel. With
`-i <small network> -f <its type>` it also saves that network in every format. It prints one `FORMAT_<ID>` line per format and the totals, and exits 1 with
`CHECK_FAILED` lines if the registry is inconsistent:

- one entry per `FileType` value, in order, with unique lower-case ids and well-formed extensions;
- `Graph::saveToFile()` writes a file for exactly the formats the registry marks exportable (11
  saves into a temporary folder; `Graph`'s own list of exportable formats is built from the
  registry), and the export extensions and default export extension are present exactly for
  exportable formats;
- `fileFormatsForFileName()` returns the expected formats for 31 file names (shared extensions such
  as `.txt`, case, multi-part extensions such as `.gkg.csv.zip`, and names that must not match);
- `defaultFormatForFileName()` resolves 35 names the way the startup and recent-files chain and the
  Recreate dataset menu do (`.txt` to Adjacency, `.lst` to the simple edge list, ...), and leaves the
  rest unresolved;
- `importFilter()`, `exportFilter()` and `fileFormatForFilter()` give, for every format, the strings
  the Import and Export dialogs show, copied from the dialog code.

With `--detect-data-dir DIR` it also covers the text decoding, the command-line option vocabulary
(`--format`, `--delimiter`, `--two-mode`, the combination rules) and the Open dialog's preview
(`src/graph/io/text_decode.*`, `open_options.*`, `open_preview.*`): decoding of known and unknown encoding names,
BOMs and the encoding list; 49 vocabulary cases and the option rules; 28 preview cases (ragged and non-square
matrices, labels, delimiters, empty fields, reserved words, edge lists, two-mode, the row, column and line caps)
and, for every adjacency, edge-list and two-mode file of the manifest in `DIR/../tools/baselines/format_detect/`,
a preview with no warning.

`run_golden_compares.sh` runs it once, with `--detect-data-dir`.

`scripts/run_gui_load_parity.sh` (not part of the golden run) loads the 85 manifest files with the GUI binary
(`SOCNETV_GUI`, run with `QT_QPA_PLATFORM=offscreen`, no window) with `--format <id>` and with `--format auto`,
and with `socnetv-cli`, and fails if nodes and ties differ.

---

#### `--detect-format`

With `-i <file>`, prints what the file format detection (`src/graph/io/format_detect.*`, WS8) finds,
without loading the file: `DETECT_KIND` (`network`, `unsupported`, `not-text`, `empty`),
`DETECT_CANDIDATES` (registry ids with scores, best first), `DETECT_NAME` (what an unsupported or
non-text file is), `DETECT_ENCODING`, `DETECT_BOM`, `DETECT_LINE_ENDING`, `DETECT_DELIMITER`,
`DETECT_COLUMNS`, `DETECT_ROWS`, `DETECT_LABELS`, `DETECT_WEAK` (no signature or shape matched),
`DETECT_SAMPLE_CUT` and `DETECT_NOTES`. Needs no `-f`. Exit status 0.

#### `--export-to <path>` and `--export-format <n>`

Loads `-i <file>` with `-f`, writes the network to `<path>` in the format `--export-format` (a number, as
`-f`; default: the value of `-f`) and stops: no kernel runs. Only the formats the app exports are accepted
(`Graph::saveToFile()`, `canExport` in the format registry); weights are written, zero-weight edges are not,
as in File > Export. Prints `EXPORT_OK`, `EXPORT_FORMAT` and `EXPORT_FILE`. Exit status 0 on success, 1 if the
load or the write fails, 2 for a format that cannot be exported. An existing file is overwritten.

```bash
./build/socnetv-cli -i src/data/Padgett_Florentine_Families.paj -f 2 --export-to out.graphml --export-format 1
```

It is the way to get the exact bytes an exporter writes, for instance to compare two builds with `cmp`.

### Kernel selection

#### `--kernel <name>`

Selects which analysis kernel to run.

Supported kernels:

* `distance` (default) — schema v1
* `reachability` — schema v2
* `walks_matrix` — schema v3
* `prominence` — schema v4
* `io_roundtrip` — schema v5
* `clustering` — schema v6
* `connectivity` — schema v7
* `matrix` — schema v8
* `vertex_connectivity` — schema v9
* `signed` — schema v10
* `gdelt` — schema v11
* `format_detect` — schema v12 (reads a manifest, not a network; see below)
* `community` — schema v13

Examples:

```bash
--kernel distance
--kernel reachability
--kernel walks_matrix
--kernel prominence
--kernel io_roundtrip
--kernel clustering
--kernel connectivity
--kernel matrix
--kernel vertex_connectivity
```

If omitted:

* `--kernel distance` is assumed.


**Basic Example (Distance kernel)**

```bash
./socnetv-cli \
  -i src/data/SmallWorld_N10_E12.graphml \
  -f 1
```
---

### Run flags (shared semantics)

These flags control *how the graph is interpreted* and/or *what extra results are computed*.

#### `-c <0|1>` / `--centralities <0|1>`

Controls whether the **distance kernel** computes geodesic-based centralities.

* `1` = compute centralities (default for distance kernel baselines: usually **1**)
* `0` = distances-only run (faster; smaller output)

Notes:

* Only meaningful for `--kernel distance`.
* For other kernels, see per-kernel constraints below.

#### `-w <0|1>` / `--weights <0|1>`

Controls whether edge weights are considered (when weights exist).

* `1` = consider weights
* `0` = ignore weights (treat as unweighted)

Notes:

* If the dataset format has no weights (or all weights are default), `-w 1` may behave the same as `-w 0`, but **still keep it explicit in baselines**.

#### `-x <0|1>` / `--inverse-weights <0|1>`

Controls how weights are interpreted when `-w 1` is enabled.

* `1` = treat weight as "strength" and use inverse weight as distance cost (common in SNA)
* `0` = treat weight directly as distance cost

Notes:

* If `-w 0`, this flag should not change results, but we still keep it explicit for stable baseline naming.

#### `-k <0|1>` / `--drop-isolates <0|1>`

Controls whether isolate vertices are removed before computation.

* `1` = drop isolates (removes isolated nodes)
* `0` = keep isolates

Notes:

* This affects N, connectivity bookkeeping, averages, and many per-node vectors. Always encode it in baseline names.

---

### Walks kernel specific

#### `--walks-length <K>`

Required only for `--kernel walks_matrix`.

Meaning:

* Computes the walks matrix `A^K`, where:

  * `XM(i,j)` = number of walks of **exact** length `K` from i to j.

Constraints:

* Must be a positive integer.
* Required when `--kernel walks_matrix`.
* Ignored / invalid for other kernels.

Example:

```bash
--kernel walks_matrix --walks-length 6
```

---

### Output modes

`socnetv-cli` runs in **one** of the following "modes":

1. normal run (prints metrics to stdout)
2. dump deterministic JSON (`--dump-json` / `-j`)
3. strict compare against a golden JSON baseline (`--compare-json` / `-p`)
4. benchmarking (`--bench`, `distance` and `prominence` kernels only)

#### `--dump-json <path>` / `-j <path>`

Writes the kernel's deterministic JSON output to `<path>`.

* Intended to generate new golden baselines.
* Output is schema-versioned and stable.

Constraints:

* Not allowed together with `--compare-json`
* Not allowed together with `--bench`

Example:

```bash
--dump-json src/tools/baselines/ErdosRenyi_N10_E10__C1_W0_IW1_DI0.json
```

#### `--compare-json <baseline.json>` / `-p <baseline.json>`

Runs the selected kernel and strictly compares output to an existing JSON baseline.

Behavior:

* Prints per-field diffs on mismatch
* Exits non-zero on mismatch (CI-safe)

Constraints:

* Not allowed together with `--dump-json`
* Not allowed together with `--bench`

Example:

```bash
--compare-json src/tools/baselines/prominence/Krackhardt_Kite_N10__PROM__V4__FT2__W0_IW1_DI0.json
```

#### `--strict`

`io_roundtrip`-kernel-specific modifier for `--compare-json`: promotes a timing regression
(actual roundtrip time vs. the baseline's recorded time) from an advisory warning to a hard
failure. Has no effect on any other kernel.

---

### Benchmarking (`distance` and `prominence` kernels only)

#### `--bench <runs>`

Runs the compute step multiple times and prints timing stats:

* `COMPUTE_RUNS`
* `COMPUTE_MS_MIN`
* `COMPUTE_MS_MEDIAN`
* `COMPUTE_MS_MEAN`
* `COMPUTE_MS_MAX`

Constraints:

* Only valid for `--kernel distance` or `--kernel prominence`
* Cannot combine with `--dump-json`
* Cannot combine with `--compare-json`

Example:

```bash
--kernel distance -c 1 -w 1 -x 1 -k 0 --bench 20
--kernel prominence --bench 20
```

---

## Per-kernel constraints summary

To avoid accidentally producing meaningless baselines:

### `--kernel distance` (schema v1)

Allowed:

* `-c`, `-w`, `-x`, `-k`
* `--dump-json`, `--compare-json`, `--bench`

Notes:

* `--bench` is also supported here and on `--kernel prominence` — no other kernel.

### `--kernel reachability` (schema v2)

Allowed:

* `-w`, `-x`, `-k` (affects the underlying distance semantics)
* `--dump-json`, `--compare-json`

Not applicable / required:

* `-c` must be `0` (centralities not used here)
* `--bench` not supported

### `--kernel walks_matrix` (schema v3)

Required:

* `--walks-length K`

Allowed:

* `-w`, `-x`, `-k` (all three are read and baked into the schema's `run` object)
* `--dump-json`, `--compare-json`

Not supported:

* `--bench`

### `--kernel prominence` (schema v4)

Allowed:

* `-w`, `-x`, `-k`
* `--dump-json`, `--compare-json`, `--bench`

Notes:

* Prominence kernel covers *many* indices; `-w/-x` materially changes several results.
* One of only two kernels (with `distance`) that support `--bench`.

### `--kernel io_roundtrip` (schema v5)

Allowed:

* `-w`, `-x`, `-k` (depending on loader semantics)
* `--dump-json`, `--compare-json`

Notes:

* Some formats will "skip export" deterministically; that is expected and baseline-stable.

### `--kernel clustering` (schema v6)

Allowed:

* `-w`, `-x`, `-k`
* `--dump-json`, `--compare-json`

Not applicable / required:

* `-c` not used
* `--bench` not supported

Notes:

* v6 verifies clustering coefficient outputs, triad census, and maximal clique counts by size.
* The `hierarchical` block holds the merge sequence of `--clustering-method` on `--clustering-input`
  with the metric of `--dissimilarity-measure`. With `--clustering-input distances` and unreachable
  pairs, each strongly connected group is clustered on its own (#297): the merges of the groups follow
  each other, numbered continuously, and a `groups` list gives each group's `members` and the
  `first_seq`..`last_seq` range of merges it owns (both 0 for an actor alone in its group). The list is
  written only when there is more than one group, so connected networks dump as before. The run prints
  `CLUSTERING_GROUPS=<n>`. With `-k 1`, the matrix is built without isolates for both inputs.

### `--kernel connectivity` (schema v7)

Allowed:

* `--connectivity-type weak|strong`
* `--dump-json`, `--compare-json`

Not applicable:

* `-c`, `-w`, `-x`, `-k` — connectivity is topology-only; these flags have no effect and should be omitted
* `--bench` not supported

Notes:

* v7 identifies weakly (BFS, arcs treated as undirected) or strongly (Tarjan's SCC, respects arc
  direction) connected components, per `--connectivity-type` (default `weak`).
* `--connectivity-type` is ignored on undirected graphs, where the two notions coincide.
* Component IDs are 1-based and assigned in BFS discovery order — **weak mode only**; strong mode
  reports a count, not per-vertex membership.

### `--kernel matrix` (schema v8)

Allowed:

* `-w`, `-x`, `-k`
* `--similarity-measure simple_matching|jaccard|pearson` (default `simple_matching`)
* `--similarity-input adjacency|distances` (default `adjacency`)
* `--dump-json`, `--compare-json`

Not applicable / required:

* `-c` must be `0` — `kernel_matrix_v8.cpp` rejects a truthy `-c` outright (`"--centralities is
  not applicable to --kernel matrix"`). Since `-c`'s CLI-wide default is `1`, **always pass
  `-c 0` explicitly** or the run fails immediately.
* `--bench` not supported

Notes:

* v8 dumps raw contents of seven `Matrix`-producing operations (adjacency, inverse, distances,
  similarity, reachability, walks, total walks) plus clique co-membership.
* Dump mode (full grid vs. row/col-sum summary) is chosen internally based on fixture size, not a
  flag.
* `total_walks` is omitted above N=50 (`kTotalWalksSkipThreshold`) — see the kernel section above.
* `--similarity-measure` selects which measure the `similarity` category runs
  (`createMatrixSimilarityMatching()` for `simple_matching`/`jaccard`,
  `createMatrixSimilarityPearson()` for `pearson`); an invalid value is rejected before the graph
  even loads.
* `--similarity-input` selects which `Matrix`-producing operation feeds the `similarity`
  category: the adjacency matrix (`AM`, default — never contains `RAND_MAX`) or the geodesic
  distances matrix (`DM`, computed unconditionally just before this category runs — contains
  `RAND_MAX` for unreachable pairs on a disconnected network). Needed to exercise a fix where
  `similarityMatrix()`'s Jaccard branch didn't exclude `RAND_MAX` from its match/ties count the
  way `distancesMatrix()` does — invisible when similarity runs on `AM`, only reachable via
  `distances`. The chosen input is echoed in `matrices.similarity.input`.

### `--kernel vertex_connectivity` (schema v9)

Allowed:

* `--conn-mode local|global`
* `--conn-source S --conn-target T` (required for `--conn-mode local`)
* `--connectivity-type weak|strong`
* `--dump-json`, `--compare-json`

Not applicable:

* `-c`, `-w`, `-x`, `-k` — topology-only; these flags have no effect and should be omitted
* `--bench` not supported

Notes:

* v9 computes local kappa(s,t) (`local` mode) or global kappa(G) (`global` mode, the default) via
  Menger's theorem / vertex-split max-flow.
* `--connectivity-type` is ignored on undirected graphs, where the two notions coincide.
* Local mode's `status` field distinguishes `"ok"` (a real value, including 0 for unreachable),
  `"adjacent"` (no finite cut exists — not a numeric answer), and `"invalid"` (bad source/target).

### `--kernel signed` (schema v10)

Allowed:

* `-w`, `-x` (`-w` has no real effect — this kernel always considers weights; `-x` controls
  `inverseWeights`)
* `--dump-json`, `--compare-json`

Not applicable:

* `-c`, `-k` — centralities are always computed, drop-isolates is not currently exposed
* `--bench` not supported

Notes:

* Reports both the standalone `bellmanFordPotentials()` probe (`potentials` section) and the real
  negative-weight-safe SSSP path (`distances` section, BC/CC/`distance_sum`/`eccentricity`) — see
  the kernel's own section above.
* On a negative cycle, per-vertex values in both sections are not meaningful — check
  `negative_cycle_detected` in each section before trusting any value there.

---

### `--kernel format_detect` (schema v12)

Allowed:

* `-i <manifest>` — the manifest, `src/tools/baselines/format_detect/manifest.tsv`, not a network file;
  `-f` is ignored and nothing is loaded
* `--detect-data-dir DIR` — the folder the manifest's file names are relative to (default: `src/data`,
  found from the manifest's folder)
* `--dump-json`, `--compare-json`

Not applicable: `-c`, `-w`, `-x`, `-k`, `--bench`.

See "Format Detection Kernel" below.

---

### `--kernel community` (schema v13)

Allowed:

* `-w` — use the tie weights; without it every tie counts 1
* `--resolution <gamma>` — above 0, default 1; above 1 gives more, smaller communities, below 1 fewer, larger ones
* `--dump-json`, `--compare-json`

Not applicable: `-c`, `-x`, `-k`, `--bench`.

See "Community Detection Kernel" below.

---

## Baseline naming convention (recommended)

When you dump JSON, bake the run flags into the filename (as already used in this repo):

* Distance v1: `__C{0|1}_W{0|1}_IW{0|1}_DI{0|1}`
* Prominence v4: `__W{0|1}_IW{0|1}_DI{0|1}`
* Reachability v2 / Walks v3 / IO v5: include kernel + schema label and any required parameters (e.g. `__WALKS_K6__V3`, `__FT2__...`, etc.)
* Clustering v6: `__CLUST__V6__FT{n}__W{0|1}_IW{0|1}_DI{0|1}`
* Community v13: `__COMM__V13__FT{n}__W{0|1}_R{gamma}` (the resolution with `.` written as `p`, e.g. `R0p5`)
* Connectivity v7: `__CONN__V7__FT{n}` (no flag suffixes — topology-only; add `__STRONG` for `--connectivity-type strong`)
* Matrix v8: `__MATRIX__V8__FT{n}__W{0|1}_IW{0|1}_DI{0|1}`, plus a trailing `__{measure}` suffix
  (e.g. `__jaccard`, `__pearson`) whenever `--similarity-measure` is not the default
  `simple_matching` — see the `TinyArc_Dir_N2_E1` baselines added for #279
* Vertex Connectivity v9: `__VCONN__V9__FT{n}` (no flag suffixes — topology-only; suffix with mode/pair, e.g. `__global` or `__local_1_3`)
* Signed v10: `__SIGNED__V10__FT{n}__W{0|1}_IW{0|1}`

This keeps baselines self-describing and prevents "wrong flags, right file" mistakes.

---


# Golden Output Dump

## Distance (schema v1)

```bash
./socnetv-cli \
  -i src/data/SmallWorld_N10_E12.graphml \
  -f 1 \
  --dump-json src/tools/baselines/SmallWorld_N10_E12__C1_W0_IW1_DI0.json
```

Flag encoding:

```
C1  = computeCentralities=1
W0  = considerWeights=0
IW1 = inverseWeights=1
DI0 = dropIsolates=0
```

---

## Reachability (schema v2)

```bash
./socnetv-cli \
  --kernel reachability \
  -i src/data/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl \
  -f 5 -c 0 -w 1 -x 1 -k 0 \
  --dump-json src/tools/baselines/reachability/StokmanZiegler_Netherlands__REACH__V2.json
```

---

## Walks Matrix (schema v3)

```bash
./socnetv-cli \
  --kernel walks_matrix \
  --walks-length 6 \
  -i src/data/Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj \
  -f 2 -c 0 -w 1 -x 1 -k 0 \
  --dump-json src/tools/baselines/walks/DunbarGelada_H22a__WALKS_K6__V3.json
```

---

## Prominence (schema v4)

```bash
./socnetv-cli \
  --kernel prominence \
  -i src/data/Krackhardt_Kite_N10.paj \
  -f 2 -w 0 -x 1 -k 0 \
  --dump-json src/tools/baselines/prominence/Krackhardt_Kite_N10__PROM__V4__FT2__W0_IW1_DI0.json
```

Flag encoding:

```
W0  = considerWeights=0
FT2 = file type =2 
IW1 = inverseWeights=1
DI0 = dropIsolates=0
```

---

## IO Roundtrip (schema v5)

```bash
./socnetv-cli \
  --kernel io_roundtrip \
  -i src/data/TinyGraphML_Weighted_Dir_N3.graphml \
  -f 1 \
  --dump-json src/tools/baselines/io_roundtrip/TinyGraphML_Weighted_Dir_N3__FT1.json
```

Notes:

* Formats without export support still produce a stable v5 JSON with:

  * performed=false
  * a `ROUNDTRIP_SKIPPED` reason string
  * canonical load signatures

Baseline directory:

* `src/tools/baselines/io_roundtrip/`

---

## Clustering (schema v6)

```bash
./socnetv-cli \
  --kernel clustering \
  -i src/data/Krackhardt_Kite_N10.paj \
  -f 2 -w 0 -x 1 -k 0 \
  --dump-json src/tools/baselines/clustering/Krackhardt_Kite_N10__CLUST__V6__FT2__W0_IW1_DI0.json
```

Flag encoding:

```
W0  = considerWeights=0
FT2 = file type =2
IW1 = inverseWeights=1
DI0 = dropIsolates=0
```

Baseline directory:

```
src/tools/baselines/clustering/
```

---

## Connectivity (schema v7)

```bash
./socnetv-cli \
  --kernel connectivity \
  -i src/data/TinyDisconnected_Undir_N6_E4.paj \
  -f 2 \
  --dump-json src/tools/baselines/connectivity/TinyDisconnected_Undir_N6_E4__CONN__V7__FT2.json
```

Strong mode, on a directed graph:

```bash
./socnetv-cli \
  --kernel connectivity \
  -i src/data/TinyArc_Dir_N2_E1.paj \
  -f 2 --connectivity-type strong \
  --dump-json src/tools/baselines/connectivity/TinyArc_Dir_N2_E1__CONN__V7__FT2__STRONG.json
```

Flag encoding:

```
CONN    = connectivity kernel
V7      = schema version 7
FT2     = file type = 2 (Pajek)
STRONG  = --connectivity-type strong (suffix omitted for weak, the default)
```

No weight or centrality flags — connectivity is topology-only.

Baseline directory:

```
src/tools/baselines/connectivity/
```

---

## Matrix (schema v8)

```bash
./socnetv-cli \
  --kernel matrix \
  -i src/data/TinyPath_N3_E2.paj \
  -f 2 -c 0 \
  --dump-json src/tools/baselines/matrix/TinyPath_N3_E2__MATRIX__V8__FT2__W0_IW1_DI0.json
```

Flag encoding:

```
MATRIX = matrix kernel
V8     = schema version 8
FT2    = file type = 2 (Pajek)
W0     = considerWeights=0
IW1    = inverseWeights=1
DI0    = dropIsolates=0
```

`--similarity-measure` example (Fix #279 — the degenerate N=2 case that used to produce NaN):

```bash
./socnetv-cli \
  --kernel matrix \
  -i src/data/TinyArc_Dir_N2_E1.paj \
  -f 2 -c 0 \
  --similarity-measure jaccard \
  --dump-json src/tools/baselines/matrix/TinyArc_Dir_N2_E1__MATRIX__V8__FT2__W0_IW1_DI0__jaccard.json
```

Baseline directory:

```
src/tools/baselines/matrix/
```

---

## Vertex Connectivity (schema v9)

```bash
./socnetv-cli \
  --kernel vertex_connectivity \
  -i src/data/TinyPath_N3_E2.paj \
  -f 2 --conn-mode local --conn-source 1 --conn-target 3 \
  --dump-json src/tools/baselines/vertex_connectivity/TinyPath_N3_E2__VCONN__V9__FT2__local_1_3.json
```

Global mode:

```bash
./socnetv-cli \
  --kernel vertex_connectivity \
  -i src/data/TinyPath_N3_E2.paj \
  -f 2 --conn-mode global \
  --dump-json src/tools/baselines/vertex_connectivity/TinyPath_N3_E2__VCONN__V9__FT2__global.json
```

Flag encoding:

```
VCONN  = vertex_connectivity kernel
V9     = schema version 9
FT2    = file type = 2 (Pajek)
```

No weight or centrality flags — topology-only. Global-mode baselines are deliberately Tiny*/toy
datasets only (see the kernel section above for why).

Baseline directory:

```
src/tools/baselines/vertex_connectivity/
```

---

# Golden Output Compare

```bash
./socnetv-cli \
  -i src/data/data_file.graphml \
  -f 1 \
  --kernel <kernel> \
  --compare-json <baseline.json>
```

On mismatch:

* Exact field differences printed
* Non-zero exit code returned

Schemas are strictly compared per version.

---

# What Is Verified

## Distance Kernel (v1)

Graph-level:

* nodes
* links_sna
* ties_graph
* directed / weighted
* avg_distance
* diameter
* disconnected_pairs
* connected

Per-node:

* CC / SCC
* BC / SBC
* SC / SSC
* EC / SEC
* PC / SPC
* distance_sum
* eccentricity

---

## Reachability Kernel (v2)

* nodes
* matrix (0/1)
* reachable_pairs
* reachable_density

---

## Walks Kernel (v3)

* nodes
* matrix (integer counts)
* walks.length
* walks.total_walks

---

## Prominence Kernel (v4)

Graph-level:

* nodes
* links_sna
* ties_graph
* directed / weighted
* metrics.density
* metrics.spectralRadius

Per-node:

Centrality:

* DC / SDC
* signedDegreePos / signedDegreeNeg / signedDegreeRatio / signedDegreeNet
* CC / SCC
* IRCC / SIRCC
* BC / SBC
* SC / SSC
* PC / SPC
* IC / SIC
* EVC / SEVC
* KC / SKC (optional, `--katz-alpha`)
* BPC / SBPC (optional, `--bonacich-alpha`)
* PN (optional, `--pn-mode all|out|in`)
* eccentricity (+ eccentricity_inf)

Prestige:

* DP / SDP
* PP / SPP
* PRP / SPRP

Floating-point values are serialized as strings.

---

## IO Roundtrip Kernel (v5)

Graph-level:
* nodes
* relations
* directed / symmetric / weighted
* ties_graph (canonical, from Graph adjacency)
* links_sna (derived)

Roundtrip-level:
* performed vs skipped export behavior (must remain stable)
* `ROUNDTRIP_EQUIV` and mismatch hints when performed
* per-relation signature bundle comparison for multi-relational datasets
  (expected relations + signatures from original load vs what reload produced)

---

## Clustering Kernel (v6)

Graph-level:

* nodes
* links_sna
* ties_graph
* directed / weighted

Metrics:

* averageCLC
* nodesWithCLC

Per-node:

* CLC
* hasCLC

Triad census:

* 003
* 012
* 102
* 021D
* 021U
* 021C
* 111D
* 111U
* 030T
* 030C
* 201
* 120D
* 120U
* 120C
* 210
* 300

Cliques:

* maximal clique counts by size
* max_clique_size
* total_cliques

---

## Connectivity Kernel (v7)

Graph-level:

* component_count — number of weakly or strongly connected components, per `--connectivity-type`
* connected — true if component_count == 1
* type — `"connected"` (undirected), `"weak"`, or `"strong"` (directed)

Per-node:

* component_id — 1-based integer, BFS discovery order. **Weak mode only** — strong mode doesn't
  track per-vertex SCC membership, only the count.

Semantics:

* For undirected graphs: standard BFS component labeling; `--connectivity-type` has no effect.
* Weak mode (default): BFS traverses both out-edges and in-edges simultaneously (treats arcs as
  undirected). Answers "how many disconnected islands exist?" independent of arc direction.
* Strong mode (`--connectivity-type strong`): Tarjan's SCC algorithm, respecting arc direction.
  Answers "can every node reach every other node via directed paths?" — a strictly finer partition
  than weak connectivity, computed by `Graph::graphStronglyConnectedComponents()`.

---

## Matrix Kernel (v8)

Graph-level:

* `run.considerWeights`, `run.inverseWeights`, `run.dropIsolates` — the flags the underlying
  computations ran with

Per-category (`matrices.*`), each with `dump_mode` (`"full"` or `"summary"`), `rows`, `cols`:

* `adjacency` — raw `AM`
* `adjacency_inverse` — raw `invAM`, plus `invertible` (bool; false for a singular matrix, #269)
* `distances` — raw `DM`
* `similarity` — raw `SCM` (or `PCC` for `--similarity-measure pearson`); measure selectable via
  `--similarity-measure simple_matching|jaccard|pearson` (default `simple_matching`), echoed in
  `matrices.similarity.metric`
* `reachability` — raw `XRM`
* `walks` — raw `XM` (fixed length)
* `total_walks` — raw `XSM`; omitted above N=50 (`kTotalWalksSkipThreshold`)
* `clique_comembership` — raw `CLQM`

`dump_mode` semantics:

* `"full"` — small fixtures dump the complete N×N grid (`data`)
* `"summary"` — large/sparse fixtures dump `row_sums`, `col_sums`, `trace`, and `sample_cells`
  (corners + center) instead of the full grid

---

## Vertex Connectivity Kernel (v9)

Graph-level:

* `mode` — `"local"` or `"global"`
* `connectivity_type` — `"weak"`, `"strong"`, or `"undirected"`

Local mode (`local.*`):

* `source`, `target` — the requested pair
* `status` — `"ok"` (`value` holds kappa(s,t)), `"adjacent"` (no finite cut exists, no `value`), or
  `"invalid"` (bad source/target, no `value`)
* `value` — present only when `status == "ok"`; 0 is a valid answer (target unreachable from source)

Global mode (`global.*`):

* `value` — kappa(G); 0 means the network is already disconnected

Semantics:

* Local: Menger's theorem via vertex-split max-flow (Edmonds-Karp). Weak mode treats edges as
  bidirectional; strong mode respects arc direction, so kappa(s,t) can differ from kappa(t,s).
* Global: minimum local connectivity over all non-adjacent pairs (unordered for weak/undirected,
  ordered for strong), pruned by a minimum-degree bound (Whitney's inequality).
* Complete graphs need no special case: with no non-adjacent pair to test, the degree bound itself
  is the answer (kappa(K_n) = n-1).

---

# Micro-Benchmarking Mode (Distance and Prominence Kernels Only)

The CLI provides benchmarking for `DistanceEngine`-based work, via `--kernel distance` or
`--kernel prominence`.

```bash
./socnetv-cli \
  -i dataset \
  -f type \
  -c 1 -w 1 -x 1 -k 0 \
  --bench 20
```

Outputs:

```
COMPUTE_RUNS
COMPUTE_MS_MIN
COMPUTE_MS_MEDIAN
COMPUTE_MS_MEAN
COMPUTE_MS_MAX
```

Constraints:

* Cannot combine with `--dump-json`
* Cannot combine with `--compare-json`
* Only supported with `--kernel distance` or `--kernel prominence`

---

# Automated Regression Scripts

## Golden Comparisons

```
scripts/run_golden_compares.sh
```

Validates:

* Distance (v1)
* Reachability (v2)
* Walks (v3)
* Prominence (v4)
* IO Roundtrip (v5)
* Clustering (v6)
* Connectivity (v7)
* Matrix (v8)
* Vertex Connectivity (v9)

Fails on any mismatch.

---

## Performance Benchmarks

```
scripts/run_benchmarks.sh
```

Validates median compute times for the `distance` and `prominence` kernels.

Machine-aware baseline sets supported.

---

# Baselines

Distance baselines:

```
src/tools/baselines/distance/
```

Reachability baselines:

```
src/tools/baselines/reachability/
```

Walks baselines:

```
src/tools/baselines/walks/
```

Prominence baselines:

```
src/tools/baselines/prominence/
```

IO baselines:

```
src/tools/baselines/io_roundtrip/
```

Clustering baselines:

```
src/tools/baselines/clustering/
```

Connectivity baselines:

```
src/tools/baselines/connectivity/
```

Matrix baselines:

```
src/tools/baselines/matrix/
```

Vertex Connectivity baselines:

```
src/tools/baselines/vertex_connectivity/
```

See: [`src/tools/baselines/BASELINES__README.md`](../src/tools/baselines/BASELINES__README.md)

---

# Regression Discipline

Rules:

* Schema changes are allowed; regenerate the affected baselines in the same commit and review the diff
* New kernel → next number in sequence
* Deterministic ordering always
* Explicit failure on mismatch
* Baselines are updated only for deliberate semantic fixes

The CLI is the architectural safety harness of SocNetV.
