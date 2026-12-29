# Changelog

All notable changes to this project are documented in this file. 

## [3.9] – Dec 2026

### New Features

  - **Community detection** (#258): `Analyze > Communities and Subgroups > Community Detection (Louvain)`
    finds the communities of the network by optimizing modularity and reports the number of communities,
    the modularity of the division and the members of each. A dialog sets the resolution (above 1 gives
    smaller communities), whether to use the tie weights, and whether to store each actor's community as
    the attribute `community` (off by default; saved in GraphML and GML files). `Layout > Node Color by
    Community` gives each community a color. Directed networks are read as undirected, the weights of both
    directions added; networks with negative ties are refused. The result is the same on every run.
    Command line: `socnetv-cli --kernel community` with `--resolution`. Interactive-script commands
    `report-communities` and `layout-community-color`.
  - **Nodes can be removed in multirelational networks** (#57): `Edit > Remove Node` removes the node
    from every relation, with its ties in each, after asking you to confirm. Before, it refused. Removing
    a node also leaves no stale entry behind that made a removed node still count as existing, and a tie
    of weight 0 to it is removed too. New interactive-script command `remove-node`.
  - **Eight more Famous data sets**, all in GML: Les Miserables coappearances (77 nodes, weighted),
    the dolphins of Doubtful Sound (62), books about US politics (105), American college football
    (115, conference as node value), adjectives and nouns of David Copperfield (112), the C. elegans
    neural network (297, directed, weighted), the coauthorship network of network scientists (1,589,
    weighted) and the Western States Power Grid (4,941). Each shows its description and the citation
    its compilers ask for when it is loaded, and they are listed in the manual and its references.
  - **Text notes on the canvas** (#22): `Edit > Add Text Note...`, or right-click an empty spot and
    choose `Add Text Note Here...`, puts a piece of text of one or more lines on the canvas, e.g. a
    title or a remark about part of the network. Drag it to move it, double-click it to edit it in
    place (Escape drops the change, Ctrl+Return keeps it), or right-click it to edit in a dialog,
    change its size or color, or delete it. A note is not a node: it is kept in the network apart
    from the nodes and ties, and no count, measure, layout or report sees it. Notes are saved in
    GraphML files and read back; the other formats cannot hold them, and saving to one says so.
    Interactive-script commands `add-note`, `edit-note` and `delete-note`.
  - **Structural balance analysis** (WS18 P4, #305): classify triads in undirected signed
    networks as balanced/unbalanced (Heider/Cartwright-Harary), plus a network-level balance
    ratio. Available via `socnetv-cli --kernel signed` and a new report writer.

  - **Structural balance for directed signed networks** (WS18, #303): Structural Balance and
    Clusterizability now accept directed networks. Balance is read on the semicycles, as Cartwright
    and Harary defined it for signed digraphs: the direction of a tie is ignored and each pair of
    actors has one sign (a tie one way, or ties both ways that agree). A pair with a positive tie one
    way and a negative tie the other has no sign: triads containing it are reported as "undefined"
    and left out of the balance ratio, the pairs are listed, and the network is not clusterizable.
    The reports, the What's This help and the manual explain this. New scripting commands
    `report-structural-balance` and `report-clusterizability`.

  - **Frustration index** (WS18): how far a signed network is from structural balance. It is the
    fewest ties that disagree with some split of the actors into two sides (positive ties across the
    split, negative ties inside a side), or equivalently the fewest ties to remove or re-sign to make
    the network balanced; 0 means balanced. The report gives the index, the degree of balance
    (1 minus index over ties), a weighted version that adds up tie strength, and a best split, the
    side (0 or 1) of every actor. Parts of the network with up to 28 actors on cycles are solved
    exactly; larger parts get an upper bound from a repeatable annealing search, and the report says
    so. *Analyze > Communities > Frustration Index* (Ctrl+U, Ctrl+I), the Control Panel Communities
    list, `socnetv-cli --kernel signed` (`frustration` block) and `report-frustration` in scripts.

  - **Layout by faction and Color by faction** (WS18, #307): for a signed network, *Layout* places the
    two sides of a best split (the factions, when the network is balanced) on two circles side by
    side, and colors them blue and orange. The status bar says whether the network is balanced, or
    how many ties disagree with the split. Scripts: `layout-faction`, `layout-faction-color`.

  - **Clusterizability test** (WS18, #304): for an undirected signed network, tells whether it
    splits into exactly two factions, friendly inside and hostile between (the strong theorem of
    structural balance), and lists each node's faction. Unlike the triad balance ratio it looks at
    every cycle, so it can fail on a network with no closed triad at all. *Analyze > Communities >
    Clusterizability*, the Control Panel Communities list, and `socnetv-cli --kernel signed`.

  - **One Open network dialog for every format** (WS8, #314): *File > Open*, every *File > Import*
    entry, a recent file and a file given on the command line now open the same dialog, in place of
    the encoding preview and the question boxes that followed it (node labels? delimiter? import
    mode? weighted or simple list?). It reads the start of the file and detects the format and the
    text encoding from the content (UTF-8, UTF-16 with or without a byte-order mark, ISO-8859-1 for
    a file that is not valid UTF-8), preselects them, and shows on one page the options of the
    format: node labels and the column delimiter of an adjacency matrix, the delimiter of an edge
    list, the import mode of a two-mode sociomatrix. A preview, as a table or as text, follows
    every change and warns about what the parser would refuse, for instance "Row 4 (line 4) has 23
    columns, row 1 has 24: not a rectangular table". The delimiter, labels and import mode are
    remembered for each format. A file that is binary or empty cannot be opened, and neither can a
    GraphML, GML, Pajek, GraphViz, UCINET or GDELT file with another format chosen; the formats
    that look alike (a square 0/1 matrix, the two edge lists) stay your choice. A GDELT file chosen
    in the dialog (events or GKG, also as the `.zip` GDELT publishes) is recognised from its content,
    and *Open with the GDELT options...* continues in *Network > Create from GDELT...* with the
    file, the network type and the from-disk source already set.

  - **Open a network from the command line without a dialog** (WS8): `socnetv --format <format>
    file` opens any format with no dialog, for scripts and other programs. `--format` takes `auto`
    (detect the format from the content), a format name (`graphml`, `pajek`, `adjacency`,
    `graphviz`, `ucinet`, `gml`, `edgelist_weighted`, `edgelist_simple`, `twomode`, `gdelt_gkg`,
    `gdelt_events`) or its number. The options `--delimiter`, `--labels` and `--two-mode`, and the
    `--gdelt-*` options of `socnetv-cli`, complete it; what is left out is detected from the file,
    never taken from the remembered dialog options, so the same command gives the same network
    everywhere. A wrong value exits with status 2 before any window opens, and a failed load exits
    with status 1. When the load ends one line goes to the standard error:
    `SOCNETV_LOAD ok=1 format=adjacency nodes=4 ties=4 file=...`. `--encoding` now loads GraphML,
    GML, Pajek, GraphViz and UCINET files at once and shows the dialog, with the encoding fixed,
    for the other formats. With `--interactive-script`, the script starts when the load has finished.

  - **Export to GML** (#316): *Network > Export to other... > GML...* writes the active relation as a GML
    file: the directed flag, the nodes with their ids and labels, and the ties with their weights
    (negative weights included) and edge labels. Positions, colors, custom attributes and the other
    relations are not written. A GML file written by SocNetV loads back to the same network, and other
    GML readers get the same ties, weights and labels. Two-mode sociomatrix files stay import-only: there
    is no bipartite model yet to write them from.

  - **Write a network from the command line**: `socnetv-cli --export-to FILE [--export-format N]` loads
    `-i` and writes it in any exportable format, for scripts and for comparing the output of two builds.

### Improvements

  - **GML reader and writer rewritten** (#8): the reader now parses GML as nested `key value` lists
    instead of line by line. It reads node positions, shapes and colors (`graphics [ x y type fill ]`
    or `center [ x y ]`, scaled to the canvas), edge colors, and every other plain node or edge key
    (`value`, `gender`, `group`, ...) as a custom attribute, and it skips lists it does not know
    (`LabelGraphics`, an `info [ ... ]` block in an edge) without losing the keys around them. Before,
    `graphics` was never recognised, so positions, shapes and colors from graph editors were dropped,
    and a nested list closed its node or edge early (the `weight` after it was lost). The writer now
    saves positions, shapes, colors and custom attributes, so a GML round trip keeps them. The
    reserved-word check of the first line ignores quoted text, so a creator or title that contains
    "network" no longer refuses the file. The manual lists the supported GML elements.

  - **Tab-delimited adjacency matrices and edge lists** (#315, #302): the column delimiter list of
    the Open network dialog has a *Tab* entry, and `--delimiter tab` (and `-d tab` of `socnetv-cli`)
    selects it. A tab splits a row as it is, so empty cells are kept and labels may hold spaces;
    "Space or tab" still treats any run of spaces and tabs as one separator. A file whose tab
    delimiter is certain (a GDELT-style export opened as Adjacency, for instance) is read with Tab.
    An empty matrix cell or an empty edge-list field is refused with its position ("Element (2, 2)
    is empty"). When a row has the wrong number of fields and the row starts or ends with the
    delimiter, the error, the preview and the delimiter list's tooltip say that a delimiter at either
    end adds an empty field and that every row needs one, or none. Format detection reads a square
    table with an empty cell, or with a delimiter at the end of some rows, as an Adjacency matrix
    (it used to offer an edge list or nothing), so the preview and the error name the cause.
    The Open dialog disables Open when the chosen format's reader is sure to refuse the content (an
    empty cell, rows of another length, a matrix that is not square, a reserved word) and says so.

  - **File format detection** (WS8): a new helper recognises the 11 formats from a file's content,
    plus the formats SocNetV cannot read (GEXF, GDF, VNA, JSON, other XML) and binary files, by
    signature and by the shape of delimited text, and reports the encoding, delimiter and whether
    the first line holds node labels. A square numeric table with a few rows of another length is
    taken for an adjacency matrix with a damaged row, so that the dialog can say which row. The new
    `format_detect` kernel of `socnetv-cli` (the twelfth) and `--detect-format` check it on the
    85 data files, on 1,145 variants of them (encodings, line endings, extensions) and on every
    prefix of each; an independent classifier written separately cross-checks the labels.

  - **One table of file formats** (WS8): the file dialogs' filters, the extensions, the format names
    in the status bar, the default export extension and the `-f` help of `socnetv-cli` all read one
    format registry. `--check-formats` checks it. An unknown text encoding now decodes as UTF-8
    instead of crashing the parser.

  - **GDELT co-mention networks** (WS20): *Network > Create from GDELT...* (also in the *Auto
    Create* box) builds a network from the GDELT Global Knowledge Graph. Download a window of
    GDELT's 15-minute files (English, translated, or both; a *Latest* button; a size estimate that
    warns above about 100 MB) or open GKG files from disk. Persons, organizations, themes or
    locations become nodes, and two are tied by the number of articles mentioning both. Each tie
    carries the mean article tone as the edge attribute `avg_tone`, and ties can be colored from
    red (negative) to blue (positive) by it. Files GDELT has not published are retried and then
    skipped, and a download can be cancelled. On macOS the download goes through the system
    `curl`, because the macOS Qt TLS library has no TLS 1.3, which GDELT requires. The data is from
    The GDELT Project (https://www.gdeltproject.org/); the network name carries the citation.
    A co-mention network shows media representation, not direct relationships.

    The same file type is available in `socnetv-cli` (`-f 10`), unzipped or as the `.zip` GDELT
    publishes. Options: `--gdelt-entity`, `--gdelt-min-weight`, `--gdelt-max-entities`,
    `--gdelt-add-file` (several files into one network; an article seen in more than one file
    counts once) and `--gdelt-color-by-tone`. A new `gdelt` kernel in the regression tool covers
    the network, the zip reader and the file naming. Interactive scripts get `gdelt-import` and
    `gdelt-open`.

  - **GDELT actor networks** (WS20): *Network > Create from GDELT...* also builds networks from
    GDELT's Event Database (*Network type: Actor interactions (from events)*). Nodes are the
    actors the events name, as CAMEO codes (`USA`, `GOV`, `USAGOV`, ...) or, optionally, their
    countries. An arc A -> B means A is the actor that acts (the subject of the report) and B the
    actor it is directed at. That is informative for one-sided actions (criticize, threaten, aid,
    sanction, attack); for mutual events (meetings, negotiations, joint statements) the order mostly
    follows the wording of the report, so *Undirected* merges both directions. It does not mean
    influence or power, and the actors are categories, not named individuals. The tie weight is the
    number of events or the mean Goldstein score (-10 conflict to +10 cooperation, signed); each
    tie also carries `events`, `mentions`, `avg_goldstein` and `avg_tone` as edge attributes. Events
    can be limited to cooperation or conflict, to root events, and to ties with a minimum number of
    events, and ties can be colored red (conflict) to blue (cooperation). An event listed in more
    than one file counts once. With the mean Goldstein weight, a tie whose mean is exactly 0 has
    weight 0 and shows only when zero-weight edges are shown. Event files are small (about 40 KB
    per 15 minutes).

    In `socnetv-cli`: `-f 11`, with `--gdelt-actors`, `--gdelt-weight`, `--gdelt-event-class`,
    `--gdelt-root-only`, `--gdelt-undirected` and `--gdelt-color-by-goldstein`, plus the shared
    `--gdelt-min-weight` and `--gdelt-add-file`. The `gdelt` kernel gained 15 event-network
    baselines. Interactive scripts get `gdelt-events-import` and `gdelt-events-open`.

  - **Zip archive reading** (WS20, groundwork for GDELT import): SocNetV now bundles
    [miniz](https://github.com/richgel999/miniz) 3.1.2 (MIT license) and can extract a one-entry
    `.zip` archive in memory, with a size limit checked before anything is allocated, CRC-32
    verification, and refusal of encrypted, multi-entry and directory archives. The bundled copy
    is built read-only (no file I/O, no compression code). Packagers can link the system library
    instead with `-DUSE_SYSTEM_MINIZ=ON`. The build now enables the C language for this.

  - **Golden harness tolerance widened** (#308): floating-point fields now compare at a relative
    `1e-9` instead of `1e-15`, through one named constant. The old value sat barely above the
    harness's own noise (parallel summation order, up to about `3e-16` between runs) and failed
    three cases on every run on Ubuntu 26.04, where results differ from macOS in the last digits.
    Counts and other integer results are still compared exactly.

  - Removed the old encoding preview dialog and the question boxes it led to; the Open network
    dialog replaces them for every way of opening a file.

  - **Format dispatch** (WS8): reading and writing a file now look the parser or exporter up in one table
    each, and `socnetv-cli --check-formats` compares both tables with the format registry. A format with
    no parser fails with "No parser for file format N" instead of being read as GraphML;
    `socnetv-cli` without `-f` still reads GraphML.

### Fixes

  - Hierarchical clustering of the Distances matrix (#297) no longer fails, or treats "unreachable" as
    a distance, when some actors cannot reach each other. Euclidean, Manhattan and Chebyshev refused
    such a matrix with only a status-bar message, and Jaccard and Hamming took the unreachable marker
    for an ordinary value. The distance between actors with no path is infinite, and no finite number
    can stand in for it, so the actors are now split into groups that can reach each other (strongly
    connected components; connected components in an undirected network), and each group is clustered
    on its own, with its own table of merges and dendrogram. No cluster joins actors of different
    groups. The report and the dialog's tooltip say so. Networks with no unreachable pairs, and the
    Adjacency matrix, give the same results as before.
  - Hierarchical clustering with isolated actors dropped (the Analyze menu always drops them) listed the
    wrong actors in the clusters when an isolate sat between other actors: the rows of the matrix were
    matched to the wrong vertex numbers. The rows now follow the vertices the matrix was built from.
    The same fix applies to the clique census's clustering of actors.
  - Saving a large network as Pajek, and the first check after a change of whether a network is valued
    or has negative weights, looked at every pair of nodes: the time grew with the square of the number of
    nodes. A 40,421-node, 175,692-tie network took over 5 minutes to save; it takes seconds now, and the
    file is the same. They now read the ties of each node.
  - Large networks with edge labels load and draw much faster: an edge label item (a text item with its
    own text document) is created only while edge labels are switched on. Before, every edge that had
    label text got a visible one at load whatever the setting, which cost most of the load time and made
    every repaint slow: a 40,421-node, 175,692-tie GML network loaded in 14 s (unoptimized build) and
    now loads in 5 s; a 1,589-node one repaints in 40-70 ms instead of 132 ms. Switching edge labels on
    creates them then.
  - Fixed the "Error loading network file" box showing garbled text instead of the parser's message.
  - Fixed the GML reader cutting node labels to their last word (`"John Doe"` loaded as `Doe`) and
    keeping the quotes of edge labels. The whole label is read now, and the entities `&quot;`, `&amp;`,
    `&lt;`, `&gt;` and `&#N;` are decoded, so labels from other tools and from SocNetV's own GML export
    load unchanged.

  - Fixed *File > Open*, the *File > Import* entries and recent files discarding an unsaved network
    without asking. They now ask whether to save it, after you have chosen the file and clicked
    *Open* (Cancel there keeps the network and aborts the opening); cancelling an earlier dialog
    costs nothing. *File > Open* also lists the GDELT file types in its file dialog.

  - Fixed the status bar and the window title showing the previous file name after exporting to
    GraphViz, UCINET or an edge list: every export now adopts the saved name, as the Pajek and
    adjacency exports already did.

  - Fixed undirected edges losing their label, color and custom attributes when saved as GraphML
    (#313) if the file listed them with the larger node number first. Both arcs of an undirected
    edge now carry the same data, and editing an edge's label or attributes updates both. The
    `io_roundtrip` check now compares edge data in both directions.

  - Fixed an intermittent wrong result in Degree Centrality and Signed Degree Centrality when
    isolated nodes are dropped (#312): two worker threads could overwrite each other's edge
    counter for the same node, so a connected node was occasionally treated as isolated and got a
    degree of 0. The golden script now repeats a 40-node case with 20 isolates to catch this.

  - Fixed "Edge Properties" in the edge right-click menu doing nothing: it now opens the dialog for
    the right-clicked edge, whether or not the edge was selected first.

  - Fixed a PPA build failure on Ubuntu 22.04/24.04 caused by a Qt 6.6-only API (#306).

  - Fixed the macOS installer requiring macOS 26 (Tahoe), which blocked installation on macOS 14
    and 15 (#311). The macOS build now sets its deployment target to macOS 14 (Sonoma).

## [3.8] – Sep 2026

### Improvements

  - **`centralityDegree()` parallelized** (WS15 P4): Degree Centrality's per-vertex computation
    now runs via `QtConcurrent::blockingMap`, the same pattern used by `DistanceEngine`'s
    shortest-path engine — first implementation from WS15's parallelization audit. Found and
    fixed a real thread-safety bug along the way: `Graph::edgeExists()` wrote its result through
    two `Graph`-instance member fields instead of local variables, which is safe single-threaded
    but races once called concurrently — converted to locals, benefiting every future concurrent
    edge-reading code, not just this one caller.

  - **`isSymmetric()` parallelized** (WS15 P4): checking whether the current relation's adjacency
    matrix is symmetric now checks every vertex's edges concurrently instead of one at a time.
    Found and fixed the same class of thread-safety bug as above, this time in
    `GraphVertex::reciprocalEdgesHash()`. Also removes a pre-existing duplication where
    `centralityDegree()` had to reimplement this same symmetry check inline instead of calling
    `isSymmetric()` directly, since it's now safe to call from a parallel context too.

  - **`clusteringCoefficient()` parallelized** (WS15 P4): the Clustering Coefficient computation
    now computes each vertex's local coefficient concurrently, then reduces the network-wide
    average/min/max/variance sequentially. Measured (not assumed) on a 2000-node/40,000-edge
    network: 499ms sequential vs. 84ms parallel, roughly 6x faster — the first of these three
    parallelization passes with an actually measurable wall-clock win, since each vertex's
    computation is quadratic in its neighbourhood size rather than a flat per-vertex cost.

  - **`graphTriadCensus()` parallelized** (WS15 P4): the Triad Census's O(N³) outer vertex loop
    now runs via `QtConcurrent::blockingMap`, with the 16 triad-type frequency counters reduced
    through atomics instead of a shared list. Measured on a 1000-node/10,000-edge network: 68.2s
    sequential vs. 15.4s parallel, roughly 4.4x faster — the biggest measured win of WS15 P4's
    parallelization work so far, matching this candidate's cubic complexity.

  - **Four matrix-fill operations parallelized** (WS15 P4): `graphMatrixShortestPathsCreate()`,
    `graphMatrixDistanceGeodesicCreate()`, `createMatrixReachability()`, and
    `createMatrixAdjacency()` now fill their respective matrices (SIGMA, DM, XRM, AM) via
    `QtConcurrent::blockingMap`, using a new `compactedMatrixIndex()` helper to precompute each
    vertex's row/column index instead of the old sequential-counter approach. Measured on a
    1000-node/10,000-edge network: 28.2s sequential vs. 14.6s parallel for the full matrix
    kernel, roughly 1.9x faster. Also closes a real testing gap found along the way:
    `graphMatrixShortestPathsCreate()`'s SIGMA matrix had no golden/CLI coverage at all before
    this (no accessor existed) — added `Graph::matrixShortestPaths()` and wired it into the
    matrix kernel's golden coverage.

  - **`centralityClosenessIR()`, `prestigeDegree()`, and `prestigeProximity()` parallelized**
    (WS15 P4 — final three candidates from the parallelization audit): each vertex's score now
    computes concurrently via `QtConcurrent::blockingMap`; the class-frequency/sum/min/max
    bookkeeping these three used to mutate inline (a real thread-safety hazard not present in
    earlier WS15 P4 work) now runs in a deferred sequential pass afterward, reading back each
    vertex's cached score — same split already used for `clusteringCoefficient()`.
    `prestigeDegree()` also had its own inline symmetry-check race, fixed the same way as
    `centralityDegree()`'s earlier fix. Measured on a 1000-node/10,000-edge network: IRCC+PP
    combined 297ms sequential vs. 64ms parallel (~4.6x); `prestigeDegree()` itself showed no
    measurable win at this scale (2ms vs. 9ms, both trivial), same conclusion as
    `centralityDegree()`'s. All three verified bit-identical against sequential output.

  - **`graphConnectivity()` (Graph Connectivity, κ(G)) now uses Esfahanian-Hakimi (1984)
    instead of a full O(N²) pairwise sweep** (#281): fixes a min-degree vertex `v`, tests `v`
    against every other non-adjacent vertex, then tests every non-adjacent pair among `v`'s own
    neighbors against each other — provably exact (Menger's theorem plus a pigeonhole argument),
    O(n + δ²) max-flow calls instead of O(n²). A synthetic N=2000/E=8000 small-world network that
    previously hung 30+ minutes uncancellable (#278, fixed earlier this cycle) now completes in
    ~9 seconds. The previous full-sweep algorithm is kept as `graphConnectivityNaive()` for
    correctness cross-checking (not used by any production path); a new `--verify-naive` CLI flag
    on `--kernel vertex_connectivity --conn-mode global` runs both and reports any mismatch.
    Verified identical results on every golden fixture plus 5 hand-picked networks with
    analytically-known κ(G).

  - **Distance / Average Distance / Geodesic Distances Matrix now offer a negative-weight-safe
    upgrade on refusal** (WS18 P2): previously only Diameter did this. On a network with negative
    edge weights, these Analyze → Cohesion... actions now ask "Use the negative-weight-safe
    algorithm instead?" and, on Yes, rerun via Bellman-Ford/Johnson's-algorithm reweighting
    (`Graph::graphDistanceGeodesicSigned()`/`graphDistanceGeodesicAverageSigned()`/
    `writeMatrix(..., allowNegativeWeights=true)`) instead of just refusing outright. Still
    refuses if the network has a reachable negative cycle, since shortest paths are undefined
    then regardless of algorithm.

  - **New Signed Degree Centrality measure** (WS18 P3, #300): for signed networks, splits
    out-degree by tie sign into four scores per node — positive ties sent, negative ties sent,
    their ratio, and their net (positive minus negative). Available via Analyze → Centrality and
    Prestige indices, the Prominence toolbox combo, a new `report-centrality-degree-signed`
    `--interactive-script` command, and the `prominence` CLI kernel
    (`signedDegreePos`/`Neg`/`Ratio`/`Net`). Out-degree only for now; no standardized/graph-wide
    statistics, unlike Degree Centrality.

  - **New PN Centrality measure** (WS18 P3, #301, Everett & Borgatti 2014): the standard
    purpose-built centrality measure for signed networks — a negative tie from someone themselves
    highly prominent hurts more than one from someone marginalized, propagated through indirect
    connections the same way Katz Centrality propagates ordinary ties. Three modes: undirected, and
    directed out/in (genuinely different closed-form formulas, not a simple transpose of one
    another). Strictly binary (tie sign only, magnitude discarded), matching the confirmed
    reference formula. Available via Analyze → Centrality and Prestige indices (mode dialog
    disables whichever choice the loaded network's directedness rules out), the Prominence toolbox
    combo, a new `report-centrality-pn` `--interactive-script` command, and the `prominence` CLI
    kernel (`--pn-mode off|all|out|in`).

### Bug Fixes

  - **Similarity/Pearson reports no longer produce NaN on small networks** (#279):
    `Matrix::similarityMatrix()` (Jaccard, Simple-Matching) and
    `Matrix::pearsonCorrelationCoefficients()` divided by a sample-size denominator (`ties`,
    `N-2`, `M-4`) with no guard against it being zero or negative — unlike the sibling
    `distancesMatrix()`, which already guarded this case. Since **exclude diagonal** is the
    default for the Similarity and Pearson reports, any pair whose comparison sample was fully
    excluded (e.g. a 2-actor network) produced NaN entries in the exported report instead of a
    defined value. Both methods now fall back to 0 (no evidence of similarity/correlation) when
    the sample is empty, matching the existing convention used elsewhere in the same methods
    (e.g. cosine similarity's zero-magnitude fallback).

  - **Fixed heap-allocation leaks in `Matrix` operators, `pow()`, and `ludcmp()`** (#280):
    `operator+`/`operator-`/`operator*`/`operator*=`, `product()`, `pow()`, and
    `expBySquaring2()` all leaked a heap-allocated `Matrix` on every call — `pow()` in
    particular is used by the "Walks of given length" report (`XM = AM.pow(length)`), so every
    such report leaked. Converted to return by value (RVO) instead of `new` + reference return;
    `operator=` now takes its argument by `const&` so it can bind the resulting temporaries.
    Also fixed a smaller, unrelated leak in `ludcmp()`'s zero-row early return, which — unlike
    its sibling early-return paths — didn't free its scaling buffer before returning. Measured
    with `leaks` on the walks kernel: 137 leaks (4784 bytes) before the fix, 56 leaks (896
    bytes) after — the remainder is unrelated pre-existing allocations, not part of this fix.

  - **`similarityMatrix()`'s Jaccard measure no longer false-positives on shared unreachability**:
    unlike `distancesMatrix()`, `similarityMatrix()`'s Jaccard branch didn't exclude `RAND_MAX`
    (the "unreachable" sentinel) from its match/ties count. Invisible when similarity runs on
    the adjacency matrix (never contains `RAND_MAX`), but real when run on a Distances matrix
    (`graph_reports.cpp`'s `DM` path) on a disconnected network — two actors both unreachable
    from some third node counted as a positive match instead of being excluded. Verified live
    impact before fixing: on a 6-node network with an isolated vertex, one cell read `0.75`
    (a false-positive similarity from three shared-unreachable columns) pre-fix vs. `0.0`
    post-fix. Also hardened three smaller `Matrix` issues found during the same audit, none
    currently reachable by any caller: `product(..., symmetry=true)` could write out of bounds
    if `A.rows() != B.cols()` (now guarded, matching the existing dimension-mismatch check);
    `productByVector(..., leftMultiply=true)` computed the wrong output length and read out of
    bounds for non-square input (fixed to match its own documented contract); and
    `distancesMatrix()`/`similarityMatrix()`/`pearsonCorrelationCoefficients()`'s assumption
    that the input is always square is now documented explicitly.

  - **`prestigeDegree()` no longer leaks one `QHash` per vertex**: `inEdgesEnabledHash()`
    heap-allocates a fresh `QHash` on every call, but the loop reassigned the same pointer
    variable each iteration without freeing the previous one — only the last iteration's
    allocation was ever freed. Found while auditing this function as a WS15 P4 parallelization
    candidate; fixed independently of that work since it's a real bug regardless.

  - **`socnetv-cli` no longer silently misparses invalid numeric flag values**: `-f`/`--format`
    and every other integer/double-valued option (`--two-mode`, `--labels`, `--centralities`,
    `--weights`, `--inverse-weights`, `--drop-isolates`, `--bench`, `--walks-length`,
    `--conn-source`, `--conn-target`, `--katz-alpha`, `--bonacich-alpha`, `--bonacich-beta`) used
    `QString::toInt()`/`toDouble()`, which silently return `0` on unparseable input instead of
    failing — e.g. `-f graphml` (instead of `-f 1`) silently became `-f 0`, and the loader still
    "worked" via its file-extension auto-detection fallback, completely masking the mistake.
    All of these now reject invalid input with a clear error naming the flag and the bad value.

  - **Betweenness Centrality (BC/SBC) could come out slightly too high on some weighted
    networks** (#283): `DistanceEngine::dijkstraSSSP()`'s tie-breaking bookkeeping wasn't fully
    updated when a vertex's distance was revised to a strictly shorter value during the same
    source's traversal — its predecessor list could retain an entry from an earlier, superseded
    relaxation, and its shortest-path count was set to a fixed value instead of inherited from
    the relaxing predecessor. Only affects weighted networks where a vertex can be relaxed more
    than once before reaching its final distance; distances and every other measure are
    unaffected. Found by cross-checking BC output against an independent library on a new
    hand-built regression fixture (`WeightedTies_Dir_N5_SigmaRegression`, added in Pajek/
    GraphML/DL). Three existing golden baselines (`DunbarGelada_H22a`,
    `StokmanZiegler_Netherlands`, `Krackhardt_Kite_N10`) carried the old, slightly-too-high
    values and are corrected — every other field in all three is unchanged. Also replaced
    `dijkstraSSSP()`'s exact-equality tie comparison with a relative-tolerance one, closing a
    related (separately latent) floating-point-precision risk in the same neighborhood of code.

  - **Weighted-network diameter could come out too high** (#286): diameter was tracked as a
    running max over every relaxation event during `dijkstraSSSP()`'s traversal, not the max of
    each vertex's final distance — a vertex relaxed more than once could leave a stale, larger
    intermediate value as "the diameter." Fixed by computing diameter from final per-vertex
    distances after each source's SSSP run completes. Confirmed on `WeightedTies_Dir_N5_
    SigmaRegression`: reported diameter 289 (the largest raw edge weight in the network) instead
    of the correct 22, independently verified. Only `graphDiameter()` was affected — BC, CC, and
    every other distance-derived measure read final distances directly and were already correct.
    New golden baseline pins the fix; the network had prior golden coverage for other measures
    but none that exercised diameter specifically, which is how this went undetected.

  - **Graph-wide average distance could be roughly doubled, or far worse on disconnected
    networks** (#287): the distance sum feeding `avg_distance` was accumulated twice — once
    inline during BFS/Dijkstra relaxation, and again independently inside the Closeness
    Centrality computation, which (correctly, for CC's own purposes) includes the "unreachable"
    sentinel in its running sum. Both values fed the same graph-wide total. Fixed by accumulating
    the sum exactly once, from each vertex's final settled distances, after SSSP completes.

  - **Per-vertex Eccentricity Centrality (EC/SEC) could be overstated** (#288): same
    relaxation-event-tracking shape as #286's diameter bug, just per-vertex instead of
    graph-wide — eccentricity was updated live during relaxation instead of computed once from
    each vertex's final settled distances. Affects any weighted network where a vertex is relaxed
    more than once before reaching its true distance.

  - **Dijkstra could silently drop correct, shorter paths on weighted networks with fractional
    distances** (#289): `GraphDistance`, the priority queue's node type, stored `distance` as
    `int` — routine with `inverseWeights` or Johnson's-algorithm reweighting, where tentative
    distances are usually fractional. Any distance under 1.0 truncated to 0, corrupting the
    min-heap's pop order and permanently losing later, correct relaxations through a vertex
    popped too early. Fixed by widening to `qreal`.

  - **Reachable-pair count inflated on disconnected networks** (#290): same relaxation-event
    shape as #287/#288 — the geodesics/reachable-pair counter incremented once per relaxation
    event rather than being derived from final settled state, over-counting whenever a pair was
    relaxed more than once before settling. Fixed by computing it once, post-hoc, from the final
    distance matrix.

  - **Betweenness and Stress Centrality (BC/SC) could be exactly double their correct value on
    directed networks with fully reciprocal ties** (#291): the undirected-halving step (dividing
    by 2 to correct for each undirected edge appearing as two directed DAG entries) was gated on
    whether every tie happened to have a reciprocal counterpart, not on whether the graph's
    declared mode is actually undirected. A genuinely directed network (e.g. corporate interlocks
    with mutual ties) has every edge reciprocal without being undirected, so BC/SC — which should
    treat `(s,t)`/`(t,s)` as distinct ordered pairs there — were incorrectly halved.

  - **Stress Centrality (SC) could read as 0 almost everywhere on weighted networks** (#292):
    Dijkstra's SC accumulator was only incremented on a *tied* shortest path, never on a vertex's
    first, strictly-shorter relaxation — the overwhelmingly common case. Unweighted (BFS) graphs
    were unaffected.

  - **Stress Centrality (SC) could still be wrong after #292's fix, even where it wasn't zero**
    (#293): incrementing SC live during relaxation counts edges from paths that are later
    superseded by an even shorter path discovered in the same run — the same "relaxation event,
    not final state" shape as #287/#288/#290. Fixed by computing SC post-hoc from the settled
    shortest-path predecessor DAG, in the same Brandes back-propagation pass Betweenness
    Centrality already uses, instead of a live counter.

  - **Graph diameter truncated to an integer on weighted networks** (#294): `diameter` was the
    one distance-derived metric still typed `int` — `avg_distance`, Closeness Centrality, and
    eccentricity all already reported the exact fractional weighted value. Changed to `qreal`
    end to end (engine, `Graph` API, CLI, GUI dialogs) so diameter tracks the same metric as
    everything else: hop count when unweighted, the true weighted geodesic distance when edge
    weights are considered.

  - **Single-pair geodesic distance truncated to an integer on weighted networks** (#298): same
    truncation bug as #294 (diameter), just in `Graph::graphDistanceGeodesic()` instead —
    confirmed real on a weighted network with `inverseWeights`, where distances are routinely
    fractional. Changed to `qreal` end to end, including the Analyze → Cohesion... → Distance
    dialog that displays it.

  - **Hierarchical clustering corrupted every merge on any graph with an isolated vertex**
    (#295): Step 1's cluster-index population skipped isolated vertices, but the paired
    dissimilarity matrix always sizes itself to include every enabled vertex, isolates included.
    The mismatch left an unindexed matrix row that every subsequent merge decision and
    linkage-distance update still scanned and folded in, corrupting the whole dendrogram — up to
    and including a spurious merge where a cluster was merged with itself. Fixed by giving every
    enabled vertex, isolates included, its own singleton cluster entry, matching the matrix.
    Independently verified via a standalone hierarchical-clustering reimplementation.

  - **Hierarchical clustering's "average-linkage (UPGMA)" method was actually WPGMA** (#296):
    the linkage-update formula — an unweighted mean of the two prior cluster distances — is
    WPGMA (Weighted Pair Group Method with Arithmetic mean), not true UPGMA (which weights by
    each old cluster's member count). The two formulas only agree when the merging clusters
    happen to be equal-sized, so simple test cases looked correct while real UPGMA use diverged
    silently. Relabeled the existing method "WPGMA" and added a genuinely size-weighted
    `Average_Linkage_UPGMA` method alongside it, so both are now independently selectable (GUI
    dialog and `--clustering-method single|complete|average|upgma`). Independently verified
    via a standalone size-weighted-average-linkage reimplementation.

  - **`socnetv-cli` golden-compare harness silently hard-failed on a legitimate `"nan"` value**:
    every numeric-string comparison helper (`cmpNumStrTol` and its per-kernel
    `cmpNodeFieldNumStrTol`/`cmpNumStrArray` variants) treated a non-parseable string as a
    mismatch, including the literal `"nan"` a 0/0 ratio legitimately renders as (e.g. Stress
    Centrality when no shortest path passes through a vertex, or reciprocity on a graph with no
    ties) — even when both the expected and actual baseline agreed it was `"nan"`. Never
    triggered before now since no existing baseline had hit that exact case. Both sides literally
    `"nan"` is now checked explicitly and treated as a match before the numeric parse.

  - **A negative-weight-safe distance computation could silently mask the negative-weight
    refusal for every later ordinary computation on the same graph** (WS18 P2): `DistanceEngine::
    compute()`'s result cache recorded only that *some* distance/centrality result was cached,
    not which mode (plain Dijkstra/BFS or negative-weight-safe Johnson's algorithm) produced it.
    Switching modes on the same graph — e.g. upgrading one Analyze action to the negative-weight-
    safe path, then requesting an ordinary computation from a different action — silently reused
    the wrong mode's stale cached result instead of recomputing, so the refusal dialog stopped
    appearing at all for the rest of the session. Fixed via a new state flag that invalidates the
    cache on a mode mismatch. Reproduced and confirmed fixed via the GUI.

  - **DL and Adjacency format parsers silently dropped negative-weight edges on import** (#285,
    WS18 P0): both gated edge creation on `edgeWeight > 0` — no error, no warning, just a missing
    edge. Every other format parser (Pajek, GraphML, GML, EdgeList, DOT) already created an edge
    on any non-zero weight; both gates now match. Found while building `kernel_signed_v10`'s
    golden coverage: a hand-built negative-cycle `.dl` fixture loaded with an edge silently
    missing. Negative-weight golden coverage now spans all 7 supported formats, for both loading
    (`socnetv-cli --kernel signed`) and round-tripping (`run_golden_io_roundtrip.sh`) — the latter
    had no negative-weight coverage of its own before now.

### Testing / CI

  - **`socnetv-cli`'s ten kernel families now cover directed/undirected × weighted/unweighted ×
    isolates/disconnected-components for every kernel** (WS6.8): closes a coverage gap where
    baselines were accepted once, at dump time, without independent verification against a
    hand-computable ground truth, and where disconnected graphs/isolated vertices had no
    dedicated fixtures at all despite being exactly the condition several of the bugs above
    (#287, #288, #290, #292–#294) needed to manifest. Every kernel family's baselines are now
    independently verified against ground truth computed outside SocNetV (by hand or a standalone
    script), not just accepted as self-consistent with a prior run.

  - **`connectivity` kernel gains a `reciprocity` JSON block** (WS6.9): `Graph::graphReciprocity()`
    (the arc-level ratio) and its companion dyad-level ratio and raw tie/pair counts previously
    had no CLI coverage at all — computed, used by the HTML report, but never independently
    verified or protected against regression. New public accessors
    (`graphReciprocityDyad()`/`graphReciprocityTiesReciprocated()`/`graphReciprocityTiesTotal()`/
    `graphReciprocityPairsReciprocated()`/`graphReciprocityPairsTotal()`) plus a new JSON block on
    every `connectivity` kernel run, independently verified against hand-derived tie/pair counts
    on two networks with differing reciprocity profiles.

  - **`matrix` kernel gains a `dissimilarity` JSON category** (WS6.9): `Graph::createMatrixDissimilarities()`
    had no CLI coverage. New `--dissimilarity-measure euclidean|manhattan|jaccard|hamming|chebyshev`
    flag (mirroring the existing `--similarity-measure`), independently verified by hand-deriving
    Euclidean distances from a small fixture's adjacency rows and by independently recomputing a
    sample cell from raw source data on a 500-node fixture.

  - **`clustering` kernel gains a `hierarchical` JSON block** (WS6.9): `Graph::graphClusteringHierarchical()`
    had no CLI coverage. New `--clustering-method single|complete|average|upgma` and
    `--clustering-input adjacency|distances` flags (reusing `--dissimilarity-measure` for the
    metric) dump the full merge sequence and linkage levels. Wiring this in surfaced #295 and
    #296 above. Independently verified via a standalone hierarchical-clustering reimplementation.

  - **`prominence` kernel gains a `metrics.spectralRadius` field** (WS6.9): `Graph::estimateSpectralRadius()`
    — the dominant-eigenvalue estimate Katz/Bonacich Centrality depend on internally — had no CLI
    coverage of its own. Always computed alongside the existing centralities; independently
    verified against a standalone eigendecomposition on five fixtures spanning directed/undirected,
    weighted/unweighted, and isolated/disconnected graphs, including the degenerate nilpotent
    (all-zero-eigenvalue) case on a directed acyclic chain.

  - **`matrix` kernel gains a `matrices.spectral_radius` block** (WS18 P3 prep): dumps
    `has_negative_entry`, `bound` (a safe upper bound via Gerschgorin's theorem, valid on any
    matrix including signed ones), and `exact` (the true dominant eigenvalue via power iteration,
    only present when the matrix is non-negative — meaningless otherwise). New
    `Matrix::spectralRadiusBound()`/`spectralRadiusExact()`/`hasNegativeEntry()` and
    `Graph::hasNegativeWeight()` are prep for PN centrality's convergence guard, which needs to
    dispatch between the two depending on whether the network is signed. Includes a dedicated
    signed-fixture baseline so the signed/Gerschgorin branch actually gets regression-tested, not
    just the non-negative path every other fixture exercises.

  - **`graph.symmetric` added to every kernel's JSON output** (WS6.9): `Graph::isSymmetric()` was
    printed to `socnetv-cli`'s console output (`SYMMETRIC=...`) but never actually written into
    any kernel's JSON, so it was never regression-tested despite looking present in every run.
    Added alongside the existing `graph.directed`/`graph.weighted` in all nine kernels that carry
    a `graph` block, closing three pre-existing `weighted`-compare gaps (`connectivity`/`signed`/
    `vertex_connectivity` dumped it but never compared it) and a `metrics.density`-compare gap
    (`walks_matrix`/`reachability`) found along the way. Independently verified against the
    already-verified reciprocity baselines: a directed network with 100% reciprocal ties reports
    `symmetric=true`; one with no reciprocal ties reports `symmetric=false`.

  - **`run_golden_compares.sh` gains an `--update` flag**: regenerating a registered baseline
    after a deliberate semantic change previously required either hand-retyping each case's exact
    CLI flags or temporarily hand-patching the script itself. `--update` dumps fresh JSON over
    every registered baseline in one run, using a relative dataset path consistent with the
    existing baseline corpus — mirrors `run_golden_io_roundtrip.sh`'s existing `--update` mode.

## [3.7] – Aug 2026

### New Features

  - **Katz Centrality** (#10): new **Analyze → Centrality → Katz Centrality
    (KC)** measure, with full parity to the app's other prominence indices —
    HTML/CSV report, all 4 Layout → By Prominence Index variants, Filter
    Nodes by Centrality, Find Node by index score, and the prominence
    distribution chart. Katz gives each actor credit for indirect
    connections, discounted the further away they are by a user-supplied
    attenuation factor alpha (a direct tie counts full price, a 2-hop tie
    counts alpha times as much, and so on) — useful when raw Eigenvector
    Centrality collapses to zero on directed or disconnected networks. The
    dialog asks for alpha; the computation rejects and explains itself if
    alpha is too large to converge (must be smaller than 1 / the network's
    largest eigenvalue). Computed in closed form via the matrix identity
    $`I + \alpha A + \alpha^2 A^2 + \dots = (I - \alpha A)^{-1}`$ (valid for
    $`|\alpha| < 1/\lambda_{max}`$, the same geometric-series identity used
    for ordinary numbers, applied to matrices):
    $`C_{Katz} = \left( (I - \alpha A^T)^{-1} - I \right) \cdot \mathbf{1}`$.

  - **Bonacich Power Centrality** (#39): new **Analyze → Centrality →
    Bonacich Power Centrality (BPC)** measure, with the same full parity as
    Katz — HTML/CSV report, all 4 Layout → By Prominence Index variants,
    Filter Nodes by Centrality, Find Node by index score, and the
    prominence distribution chart. Like Katz Centrality, it gives each
    actor credit for indirect connections discounted by distance, but adds
    a second parameter beta that can be **negative** — in which case being
    tied to well-connected others can *hurt* rather than help a node's
    score (e.g. a buyer connected to powerful sellers has less bargaining
    power the more powerful those sellers are), and per-node scores can
    come out negative, unlike every other measure in the app. alpha is a
    free overall scale factor with no convergence bound; only beta must
    satisfy $`|\beta| < 1/\lambda_{max}`$. Distinct from the existing
    Gil-Schmidt "Power Centrality (PC)". Computed via
    $`b = \alpha (I - \beta R)^{-1} R \cdot \mathbf{1}`$, where
    $`R = A^T`$ (same directional convention as Katz).

  - **Node and Graph Connectivity** (#7): two new analyses under **Analyze →
    Cohesion**. **Node Connectivity** computes the minimum number of nodes
    that must be removed to disconnect two chosen actors. **Graph
    Connectivity** computes the same for the whole network — the fewest
    nodes that would need to be removed to disconnect it at its weakest
    point. For directed networks, both ask whether to respect edge
    direction (strong) or ignore it (weak), matching the same choice now
    offered by Connectedness.

  - **Geodesic distance distribution report** (#89): new **Analyze → Cohesion →
    Geodesic Distribution** action (also in the Control Panel combo) writes an
    HTML table of pair-count vs. integer distance bucket across all node pairs.
    Computation is cache-aware: reuses the APSP result when distances have
    already been calculated in the same session.

  - **Shortest path reconstruction and canvas highlighting** (#139): when
    computing the geodesic distance between two specific nodes (**Analyze →
    Cohesion → Distance**), the dialog now shows the full sequence of
    intermediate nodes (e.g. *A → C → D → B*) in addition to the distance
    value. BFS is used for unweighted graphs, Dijkstra for weighted ones.
    The path edges are simultaneously **selected on the canvas** — exactly as
    if the user had Shift-clicked each one — unlocking move, inspect, and
    context-menu operations on the whole path. Only edges are selected (not
    nodes) to avoid highlighting unrelated connected edges.

  - **Viewport auto-fit after layouts, loads, and window resize** (#249):
    the canvas now automatically scales and centres to show the full network
    after every layout algorithm completes, after opening a file, and after
    generating a random network. When the application window is resized, node
    positions rescale proportionally and the view re-fits once the window
    settles — eliminating the "network disappeared" problem during window drag.
    Zoom buttons, Ctrl+scroll, and Reset (Ctrl+0) are now reliable at any zoom
    level. Small networks are never scaled beyond 100%.

  - **Tomita pivot selection in clique census** (#64): the Bron–Kerbosch
    algorithm now selects a pivot vertex $`u \in P \cup X`$ that maximises
    $`|N(u) \cap P|`$ before each recursive level, and iterates only over
    $`P \setminus N(u)`$. This can reduce branch count to a single candidate
    per level on dense graphs, giving dramatic speedups on real-world networks
    without changing the set of maximal cliques reported.

  - **CLI: `--encoding` and `--interactive-script`** (#261): `--encoding
    <name>` loads the startup file with a given text codec (e.g. `UTF-8`),
    bypassing the "Preview file & Choose Encoding" dialog. `--interactive-script
    <path>` runs a plain-text script after startup, one command per line —
    `delay X` (wait X seconds) or `new` (File → New) — letting SocNetV be
    driven and profiled from the command line without manual clicking.

  - **Seven more interactive-script commands** (#262): `relation N`
    (switch relation), `unilateral` (toggle unilateral edges), `erdos N p
    directed|undirected` (generate an Erdős–Rényi network), `save path`
    (save as GraphML), and `add-node` / `add-edge source target [weight]`
    / `add-relation name` for building a network incrementally from a
    script. All dispatched through the same real event-loop/`graphThread`
    path a user action would take, not called directly.

  - **Sixteen more interactive-script commands** (#113):
    `report-centrality-degree` / `-closeness` / `-closeness-ir` /
    `-betweenness` / `-stress` / `-eccentricity` / `-power` / `-information`
    / `-eigenvector`, `report-prestige-degree` / `-proximity` /
    `-pagerank`, and `report-reciprocity` / `-eccentricity` /
    `-clustering-coefficient` / `-triad-census` — each mirrors its real
    Analyze menu action exactly, with `[weights] [inverse] [dropisolates]
    [csv]`-style tokens where applicable — giving every one of these report
    writers a headless benchmark path for the first time. The existing
    `distances` command also gained a `[csv]` token, matching the new
    Output format setting below.

  - **Export analysis reports as CSV** (#113): new **Settings → Reports →
    Output format** option (HTML/CSV) covers the matrix-family reports —
    Adjacency, Distances, Geodesics, Reachability, Laplacian, Degree,
    Cocitation, Transpose, Adjacency Inverse, Walks, and the Structural
    Equivalence Similarity/Pearson/Dissimilarities reports — every
    Centrality/Prestige report: Degree, Closeness, Closeness (Influence
    Range), Betweenness, Stress, Eccentricity, Power, Information, and
    Eigenvector centrality, plus Degree, Proximity, and PageRank prestige —
    and Reciprocity, the standalone Eccentricity report, Clustering
    Coefficient, and Triad Census. CSV files are a lean, table-only
    alternative to the full HTML report (no prose, summary stats, or
    charts) and always open in the system's default handler (e.g. a
    spreadsheet app) instead of the built-in report viewer. Clique Census
    and Hierarchical Clustering write HTML only, permanently — both
    combine several heterogeneous sub-tables (co-membership matrices, a
    dendrogram) that don't reduce to one flat CSV table. Connectedness and
    Node/Graph Connectivity were never file reports to begin with — both
    show their result in a dialog, not a report.

### Improvements

  - **Canvas rendering internals: correctness and performance pass** (#250): an eight-commit
    cleanup of `GraphicsWidget` (`ab3edf38`, `74a1ae12`, `b000f1af`, `05cbfeea`, `8e114711`,
    `f7da5f5e`, `b630aaee`, `51e239b5`). Performance: single-probe hash lookups replace double
    lookups across a dozen node/edge property setters; scene-selection queries merged into one
    pass instead of two independent re-queries per rubber-band drag; a per-resize full-scene scan
    for layout guides replaced with a maintained list; the edge lookup key — previously a
    freshly-allocated string built on every edge operation — replaced with an allocation-free
    packed integer; two hardcoded `reserve()` calls that pre-sized hash buckets for 500,000 edges
    / 10,000 nodes regardless of actual network size, removed. Correctness fixes found along the
    way: a double-free / undefined-behaviour bug in guide-item cleanup; a dangling-pointer
    double-free introduced by the guide-list change above; Select All using viewport pixels
    instead of scene coordinates; the rotation slider double-applying its transform on every
    click; and the canvas's hot-path debug logging not actually respecting the Debug Messages
    toggle. Closed out with a full Doxygen documentation pass and two dead-code removals
    (`hasNode()`, `setNodeSizeAll()`). All golden regression baselines pass unchanged throughout.

### Bug Fixes

  - **HCA uses BFS on unweighted networks** (#193): the Hierarchical Clustering
    Analysis dialog always ran Dijkstra (weighted distances), even on unweighted
    graphs. `considerWeights` is now derived from `activeGraph->isWeighted()`,
    so BFS is used on unweighted networks, matching the behaviour of all other
    distance-based analyses.

  - **Bezier curves toggle now applied at startup** (#246): edges always
    rendered as straight lines regardless of the saved setting in
    **Settings → Edge**. The toggle is now correctly applied on first load.

  - **Remove misleading "session only" labels** (#247): several preferences
    in the Edit and Options menus were annotated "session only" despite being
    persisted between sessions. Labels removed.

  - **Preserve aspect ratio for custom node images** (#122): non-square
    images set as node icons via **Edit → Node → Change shape → Custom**
    were stretched to fill the node bounding box. They are now scaled with
    `Qt::KeepAspectRatio` and centred within the node.

  - **Canvas zoom anchors to your current view** (#248): zooming in or out
    now stays anchored to wherever you last panned. Navigate to a corner of a
    large network and zoom in — the view stays there instead of jumping back
    to the network centre.

  - **Auto-fit undersized networks that are close to viewport size** (#253):
    after the #249 viewport auto-fit landed, networks whose content was only
    marginally larger than the canvas — a few percent, common on large/dense
    networks from node marker and label overhang — were shrunk noticeably
    below 100%, leaving visible empty margins on the right and bottom.
    Manually pressing Reset (Ctrl+0) always showed the network at the correct
    size. Auto-fit now only zooms out for content that's genuinely,
    substantially larger than the viewport; content close to viewport size
    uses the same tight, margin-free 100% fit as Reset.

  - **Layouts and analysis reports no longer freeze the app on large
    networks** (#254): running a layout by centrality/prestige index
    (Radial, On Levels, Node Size, or Node Color by prominence index), a
    force-directed layout (Eades, Fruchterman-Reingold, Kamada-Kawai), or
    any weighted-centrality/distance report or matrix under the **Analyze**
    menu (Closeness, Betweenness, Stress, Power, Eccentricity, the distance
    and geodesics matrices, similarity/Pearson reports, diameter, average
    distance, geodesic distribution, and more) made the whole application
    completely unresponsive for the entire computation — unable to repaint,
    receive input, or even respond to window-manager requests — on large
    networks or slow indices (e.g. Betweenness Centrality, Information
    Centrality). The app now stays fully responsive during all of these,
    showing a "please wait" indicator (status bar message and busy cursor,
    plus a progress dialog with a Cancel button) instead of appearing to
    hang.

  - **Canvas no longer takes 30+ seconds to clear on large networks**
    (#260): clearing a large network (loading a new file over one already
    displayed, or File → New) was slow — confirmed 30s to over a minute on
    a 2000-node/40,000-edge network. Two causes, both fixed: (1)
    `GraphicsNode`/`GraphicsEdge` destructors did a cascade of individual
    per-edge unlinking calls during node/edge destruction instead of one
    bulk teardown — `GraphicsWidget::clear()` now signals that a bulk clear
    is in progress so those destructors can skip the redundant work; (2)
    the dominant cost — a `QComboBox` state-sync call re-entering an
    edge-mode change handler and forcing a synchronous full-canvas repaint
    of the still-fully-rendered old network — is now correctly guarded
    against re-entry.

  - **Removing one direction of a reciprocated edge no longer deletes
    both** (#251): via **Edit → Remove Edge**, choosing which direction of
    a bidirectional edge to remove used to depend on *which* direction you
    picked — one choice correctly downgraded the edge to a single directed
    arc, the other deleted it entirely. Removing either direction now
    always downgrades to a single directed arc in the other direction, as
    expected.

  - **Remove Edge dialog showed "0 --> 0" for a rubber-band-selected
    edge** (#264): selecting a reciprocated edge by rubber-band (rather
    than clicking it directly) and then pressing Remove Edge opened the
    direction-choice dialog with both options showing "0 --> 0" instead of
    the real node numbers. Found while testing #251.

  - **Edge Properties dialog didn't ask which direction for a reciprocated
    edge** (#265): a reciprocated edge (both A→B and B→A drawn between two
    nodes) is one canvas item but two independently-stored directed arcs —
    each can have its own weight/label/color. **Edge Properties** silently
    always edited whichever direction was created first, with no way to
    reach the other direction's properties. Now asks which direction to
    edit, matching the existing behaviour of **Edit → Remove Edge**. Found
    while testing #251/#264.

  - **Information Centrality, Eigenvector Centrality, and Walks Total no
    longer freeze the app** (#263): these three computations never went
    through the distance engine, so they were correctly out of #254's
    original scope — but still fully blocked the GUI for their own
    (different-algorithm) computation. Now non-blocking, same as every
    other long-running analysis.

  - **Walks Total matrix no longer shows misleadingly precise huge numbers**
    (#266): on networks past roughly a few dozen nodes, cell values in the
    **Walks Total** report could reach hundreds of digits, printed in full
    as if exact — walk counts genuinely grow that large (the underlying
    formula is correct), but `double` only carries ~15-17 significant
    digits of real precision, so most of those digits were meaningless.
    Cell values beyond 1000 now render in scientific notation instead,
    which is honest about the precision actually available.

  - **Canvas no longer silently falls back to slow software rendering**
    (WS10): some installs had OpenGL disabled without the user ever
    choosing that — an old default, or a long-forgotten toggle — making
    large networks sluggish and unresponsive with no indication why.
    OpenGL is now enabled automatically going forward; **Settings →
    Canvas** still lets you turn it off if you need to. Generating an
    extremely large random network (e.g. Erdős–Rényi with a very high
    edge probability) could also crash the app from memory exhaustion —
    this is now refused with a warning instead.

  - **Statistics Panel now shows the correct edge count after filtering
    nodes** (#270): the Edges count could be wrong while a node filter
    (Focus on Node, Focus on Selection, and others) was active, and
    stayed wrong after clearing the filter. Fixed.

  - **"Focus on Node" now works on the first node** (#271): applying
    Focus on Node (Ego Network) — or the matching radial-by-ego-network
    layout — to the very first node in a network silently did nothing.
    Fixed.

  - **Erdős–Rényi generator now respects low edge probabilities** (#267):
    generating a random network with edge probability 0.01 always
    produced zero edges, regardless of node count. Fixed.

  - **Singular matrices now correctly reported as non-invertible** (#269):
    the Inverse Adjacency Matrix report could claim a mathematically
    singular matrix was invertible, showing meaningless huge numbers
    instead. Information Centrality had the same gap internally, silently
    computing scores from an empty result instead of reporting that the
    index isn't defined for that network. Both fixed.

  - **Self-loop edges no longer reappear after node/edge filtering**:
    filtering a network (Focus on Node, Focus on Selection, Filter Edges
    by Weight, and others) could leave a node's self-loop visible even
    after that node was hidden, showing an orphaned edge with no visible
    endpoints. Fixed.

  - **Connectedness now asks weak vs. strong for directed networks**
    (#272): checking whether a directed network is connected only ever
    checked weak connectivity (ignoring edge direction), with no way to
    check strong connectivity from the UI. Now asks which one to check.

  - **Memory corruption when computing multiple prominence indices with
    isolated nodes present** (#274, found during pre-3.7-release
    cross-platform baseline verification): `Graph::vertices()` cached its
    vertex count without accounting for which drop-isolates/count-all
    flags produced it, so a measure that always drops isolates (e.g.
    Information Centrality) could leave a stale, smaller count that a
    later measure asked to keep isolates (e.g. Eigenvector Centrality)
    would then inherit - undersizing a working array relative to the real
    adjacency matrix. Silent on macOS; a hard crash on Linux. Fixed by
    keying the cache on those flags. Also fixed: several `GraphVertex`
    score fields (Power/Information/PageRank-Prestige/Proximity-Prestige/
    Eigenvector/Katz/Bonacich centrality and their standardized variants)
    were never zero-initialized, so an isolated node skipped by its own
    measure's isolate handling could report leftover garbage instead of 0.

  - **Reciprocity report no longer shows "nan" for actors with no ties**
    (found during #113): the per-actor Symmetric/nonSymmetric columns
    divided by an actor's total tie count with no zero-guard, unlike every
    other ratio in the same report. An actor with zero inbound and
    outbound edges hit a 0/0 division, showing the literal text "nan" in
    both columns. Now reports 0 for actors with no ties, matching how the
    report already handled every other degenerate case.

  - **Progress dialog no longer lingers behind Node/Graph Connectivity's
    result dialog**: the busy dialog shown while computing was reset but
    never actually hidden (`reset()` only hides when `autoClose` is true,
    which this dialog deliberately disables), so it stayed visibly on
    screen behind the result dialog until that was dismissed. Now
    explicitly hidden before the result dialog opens.

  - **Fixed rare crashes on app quit** (found during WS7, #257): closing
    the app could crash depending on what you'd done in the session.
    `closeEvent()` explicitly deleted the canvas widget and its scene
    mid-handler, while Qt's own window-close teardown continues
    delivering events to them immediately afterward - a dangling-pointer
    crash confirmed via `lldb`/AddressSanitizer. A related crash deleted
    two node-editing actions while still attached to a live toolbar.
    Separately, exporting to PDF at least once in a session left a
    dangling internal pointer that `closeEvent()` then double-freed on
    quit. All three predate this release; none needed the deletes they
    were doing (the app's own object lifetime already made them
    redundant), so they're simply no longer deleted at those points.

  - **Node size reverted after editing a selected node** (#273): changing
    a node's size via Node Properties or Edit Selection in Data Table
    applied the new size, but it snapped back to the old one as soon as
    the node was deselected. The canvas item's deselect-restore cache
    wasn't updated by an external size change made while still selected.

  - **Layout by Eigenvector Centrality ignored "drop isolates"** (found
    during WS11): `layoutByProminenceIndex()` called `centralityEigenvector()`
    with one argument missing, so the "inverse weights" slot silently
    received the "drop isolates" value instead, and isolates were always
    kept regardless of the setting. Affects **Layout → Radial/Level/Node
    Size/Node Color by Prominence → Eigenvector Centrality** specifically;
    every other prominence index in the same menus was unaffected.

### Maintenance

  - `AUTHORS`: added Andreas as Debian package maintainer.
  - **Shipped Adjacency test dataset failed to load** (#256): one file in
    the regression suite's shipped-dataset roundtrip check
    (`TinyAdj_Dir_N3_E4_clucof.adj`) used a delimiter inconsistent with
    every other Adjacency test file, causing a parse error. Reformatted to
    match convention. Test data only, not user-facing.
  - **`GraphVertex` is no longer a `QObject`, edge-visibility updates now
    batched** (WS3): every node in a loaded network was a `QObject`
    solely to relay one internal signal — dropped in favour of a plain
    method call on its owning `Graph`, saving 16 bytes per vertex plus a
    per-vertex heap allocation (`QObjectPrivate`) entirely. Separately,
    relation switches and unilateral-edge toggles used to notify the
    canvas once per edge, each crossing to the GUI thread as its own
    queued dispatch — a large network's relation switch could mean
    thousands of individually-queued updates. Both operations now collect
    their changes and notify the canvas once, in a single batch, with the
    same per-edge canvas logic applied in a plain loop instead of via
    thousands of separate signal dispatches. All golden regression
    baselines pass unchanged; live-tested with a scripted 2000-node/
    40,000-edge network (see `roadmap_ws12_cli_scripting_mode.md`).
  - Perf benchmark baselines (`macos-arm64`, `macos-m5`) re-recorded
    against the `v3.6` tag — the committed baselines predated the WS3 M1
    DistanceEngine speedup by months, so every benchmark run was
    (correctly, but confusingly) reporting 30-70% "faster than baseline"
    on unrelated work, not evidence about whatever change was actually
    being tested. `linux-x86_64`'s baseline needs the same treatment but
    isn't reachable from this machine.
  - **Removed `qDebug()` string-formatting cost from every hot computation
    path, and made release builds quiet by default** (#268): a plain
    `qDebug()` call unconditionally builds and formats its message before
    checking whether anything will actually print it — so every debug
    statement in a hot loop was paying full string-formatting cost on
    every call, even in a normal release build with debug output off.
    Converted to Qt's category-gated `qCDebug()`, which skips argument
    evaluation entirely when its category is disabled (near-zero cost),
    across the whole codebase — `DistanceEngine`, the parsers, `matrix.cpp`,
    and every other file with a live `qDebug()` call, ~1760 call sites in
    total. Separately, a no-flag launch could silently inherit a noisy
    debug setting left over from a previous session (via the Settings
    dialog's "print debug messages" checkbox) instead of coming up quiet —
    fixed so a plain launch is always quiet regardless of what was last
    saved. Measured, same machine: `DistanceEngine` CLI operations 43×–59×
    faster; real GUI runs (which additionally hit contention between
    `DistanceEngine`'s parallel worker threads all logging to stderr at
    once) up to ~600× faster; GraphML/Pajek load ~1.4×–3×; Information
    Centrality ~14× (and its "this may take 2+ minutes" warning dialog,
    which hadn't been recalibrated since this cost existed, updated with
    current numbers and a higher threshold). All golden regression
    baselines pass unchanged throughout — purely a logging-mechanism
    change, no computational or behavioural difference.
  - **APSP results moved off per-vertex `QHash` onto a centralised `Matrix` pair**
    (WS5 A2): `GraphVertex::m_distance`/`m_shortestPaths` were replaced with
    `Graph::m_apspDist`/`m_apspSigma` (`QHash<relation_id, Matrix>`), removing a
    hash lookup per predecessor per vertex per source that profiling found
    responsible for ~73% of `DistanceEngine::finalize()`'s samples. Measured:
    15-17% faster at 1,000 nodes, 9% faster at 7,343 nodes (`geom.net`),
    1-3% faster end-to-end in the GUI; no measurable change at ≤500 nodes,
    where this cost is too small to matter. All golden regression baselines
    pass unchanged.
  - **`Matrix`'s internal storage is now one contiguous buffer, not N+1
    separate allocations** (WS5 A3): replaced per-row heap objects with a
    single flat buffer plus a precomputed row-pointer index, removing
    7,343 of 7,344 allocations for a `geom.net`-scale matrix. Measured
    (median of 5 runs, N=7,343): 38-64% faster construction, 14-19% faster
    cell access, depending on network topology; no measurable change to
    `DistanceEngine`'s own end-to-end time, since matrix access there is a
    minority of total work next to BFS traversal. Along the way: fixed an
    out-of-bounds-write risk in `operator*` (wrong result-matrix shape,
    no current callers) and a `rows()`-vs-`cols()` bug in `swapRows()`/
    `multiplyRow()` (only correct for square matrices), and marked one
    dead method `OBSOLETE`. All golden regression baselines pass unchanged.
  - **`Matrix::inverse()`/`powerIteration()` are now cancellation-aware**
    (WS5 A5): Information Centrality and Eigenvector Centrality could not
    previously be interrupted once started — clicking Cancel was accepted
    but had no effect until the whole computation finished. Both methods now
    check the cancel flag once per outer-loop iteration (per matrix column
    for the inverse, per power-iteration step) and stop early instead of
    running to completion. All golden regression baselines pass unchanged.
  - **`MainWindow` split from one 18,540-line `.cpp` into 28 files under
    `src/mainwindow/`** (WS7 MW0, #257): mechanical, behavior-preserving
    split by responsibility (network I/O, editing, analysis, layout,
    options, help, CLI scripting, async dispatch), mirroring WS2's earlier
    split of `graph.cpp`. `MainWindow` remains one class; `mainwindow.h` is
    unchanged. `mainwindow.cpp` itself is now 588 lines (constructor and
    destructor only).

## [3.6] – May 26, 2026

### New Features

  - **UCINET DL export** (#237):
    - New **Network → Export → DL…** action writes the current graph to a
      UCINET DL file in `FULLMATRIX DIAGONAL PRESENT` format.
    - Multi-relation graphs are fully supported: all relations are written as
      consecutive matrices in the `DATA:` section under a single `NM=k`
      header (no file-level separator needed — the parser already advances
      its relation counter when the source row counter exceeds N).
    - Node labels are exported in `ROW LABELS` / `COLUMN LABELS` sections,
      enabling label-preserving roundtrip.
    - `FileType::UCINET` added to `m_graphFileFormatExportSupported`; the
      CLI io_roundtrip kernel now exercises the format automatically.  Two
      existing baselines (`Bernard_Killworth_Fraternity__FT5`,
      `StokmanZiegler_Netherlands__FT5`) updated from `performed: false` to
      `performed: true, equivalent: true`.

  - **Edge List export — weighted and simple** (#238):
    - New **Network → Export → List…** action writes the active relation as a
      space-separated edge list file.
    - When the graph is weighted the user is asked whether to include weights:
      **Yes** → `source target weight` per line (`.wlst`),
      **No** → `source target` per line (`.lst`).
    - Node labels are used as identifiers; spaces in labels are replaced with
      underscores to keep the delimiter unambiguous.
    - A warning is shown when multiple relations are present (only the active
      relation is written).
    - Both `FileType::EDGELIST_WEIGHTED` and `FileType::EDGELIST_SIMPLE`
      added to the supported export list; three Tiny edge-list io_roundtrip
      baselines show `performed: true, equivalent: true`.

  - **GraphViz DOT export with full roundtrip** (#236):
    - New **File → Export → GraphViz DOT…** action writes a `.dot` file for
      the active relation (DOT has no native multi-relation concept; a warning
      is shown when more than one relation is present).
    - Export preserves: node label, color, shape, canvas coordinates
      (`pos="x,y"` — compatible with neato/fdp), and all custom node/edge
      attributes as DOT key=value pairs.
    - Edge weight, label, color, and custom attributes are written per edge.
      Undirected graphs suppress the reverse half of each symmetric pair.
    - Parser extended to read back everything that is written:
      `readDotProperties` now returns unknown attributes as a
      `QHash<QString,QString>` rather than discarding them; `pos=` is
      converted to node canvas coordinates; graph name quote-stripping fixes
      the roundtrip for quoted identifiers (`digraph "Name" { … }`).
    - `FileType::GRAPHVIZ` added to the supported export list so the CLI
      io_roundtrip regression kernel exercises the format automatically.

  - **Subgraph save format expansion** (#220):
    - The **Save Subgraph As…** dialog (reached via **Edit → Subgraphs →
      Save visible / Save selected**) now offers all seven supported export
      formats: **GraphML**, **Pajek**, **Adjacency**, **GraphViz DOT**,
      **UCINET DL**, **Weighted Edge List**, and **Simple Edge List**.
    - Format-aware fidelity warnings fire automatically before writing:
      - Custom node/edge attributes: a confirmation prompt is shown for any
        format that cannot preserve them (all formats except GraphML and DOT).
      - Single-relation-only formats (Adjacency, DOT, both Edge List variants)
        show an info notice when the subgraph has more than one relation.
    - Previously the dialog only offered GraphML, Pajek, and Adjacency.

  - **Subgraph extraction** (#218):
    - New **Edit → Subgraphs** submenu with two actions:
      - **Save visible nodes as subgraph…** — extracts all nodes currently
        visible on the canvas (i.e. not hidden by any filter) and the edges
        that run between them into an independent graph file. Always enabled
        when a network is loaded.
      - **Save selected nodes as subgraph…** — extracts the currently selected
        nodes and their inter-edges. Enabled when at least one node is selected.
    - Both actions prompt for a network name, pre-fill the save dialog filename
      from that name, and save to GraphML (which preserves all custom attributes
      and relations).
    - Vertices are renumbered from 1 in the extracted graph; all visual
      properties, custom node/edge attributes, and multi-relation structure
      are preserved.
    - Original graph remains unchanged (non-destructive).

  - **Compound AND-logic query filter** (#221):
    - New **Filter → Filter by Query…** action (`Ctrl+X, Ctrl+B`) opens the
      **Query Builder** dialog — a dynamic multi-condition filter composer
      that supports both nodes and edges.
    - The user picks a scope (Nodes or Edges), then adds one or more condition
      rows. Each row specifies an attribute key, an operator (=, ≠, >, <, ≥,
      ≤, contains), and a value. All rows are ANDed: only nodes/edges that
      satisfy every condition are kept visible.
    - Rows can be added ("+  Add condition" button) or removed (per-row "−"
      button; the last row's remove button disables itself automatically).
      The attribute key combo is populated from the graph's current node or
      edge attribute keys and is also freely editable.
    - Applies the same non-destructive snapshot/restore mechanism as all other
      filters: the result appears as a chip in the filter bar and can be
      individually removed or cleared with Restore All.
    - Numeric comparisons (>, <, ≥, ≤) automatically downcast to `double`
      when both sides are valid numbers; string comparisons fall back to
      case-insensitive lexicographic order; "contains" is always
      case-insensitive substring search.

  - **Connected components count and color-by-component layout** (#85):
    - **Analyze → Cohesion → Connectedness** now reports the number of weakly
      connected components when the network is disconnected, alongside a hint
      pointing to the new colorize action.
    - New **Layout → Node Color by Connected Component**
      (`Ctrl+L, Ctrl+C, Ctrl+0`) colors every node by its weakly connected
      component: nodes in the same component share the same color, making
      isolated sub-networks immediately visible. Up to 15 visually distinct
      palette colors are used; the palette cycles for networks with more
      components. If the network is already fully connected the action reports
      "one component" and leaves colors unchanged.
    - Both directed and undirected networks are supported. Weak connectivity is
      used throughout: two nodes are in the same component when there is an
      undirected path between them (edge directions are ignored). This is
      consistent with Gephi, igraph, and NetworkX defaults and answers the
      practical "how many disconnected islands?" question for both graph types.
      Strong connectivity (all-pairs directed reachability) remains available
      via the SSSP engine.
    - `Graph::graphWeaklyConnectedComponents()` implements the BFS, caches the
      count in `m_graphWeaklyConnectedComponents` and per-node component IDs in
      `m_vertexComponentId`. Cache is invalidated whenever the graph is
      structurally modified (same trigger as distances / centralities).
    - **Connectivity semantics** — what the app computes and reports:

      | Graph type | Topology | Components | Connected? | UI message |
      |---|---|---|---|---|
      | Undirected | All nodes reachable | 1 | yes | "connected (1 component)" |
      | Undirected | Isolated sub-networks | >1 | no | "disconnected (N components)" |
      | Directed | Every pair has a directed path | 1 | yes | "weakly connected (1 component)" |
      | Directed | A→B only, not B→A | 1 | yes | "weakly connected (1 component)" — one island, not strongly connected |
      | Directed | Two separate islands | >1 | no | "disconnected (N weakly connected components)" |

      The "connected" determination uses weak connectivity (`components == 1`)
      throughout, for both directed and undirected networks. Weak connectivity
      ignores edge direction and answers the practical "how many disconnected
      islands?" question consistently. Strong connectivity (all-pairs directed
      reachability) is a separate, stricter property available via the geodesic
      distances computation.

  - **Clustering Coefficient added to node color layout** (#37):
    - **Layout → Node Color by prominence index → Clustering Coefficient**
      (`Ctrl+L, Ctrl+C, Ctrl+G`) colors nodes by their local Watts-Strogatz
      clustering coefficient using the same blue→red gradient as all other
      prominence indices: nodes with higher clustering are warmer (red), lower
      clustering are cooler (blue).
    - Fully integrated at the same depth as the 12 existing centrality/prestige
      indices: appears in the Layout control panel combo, the analysis prominence
      combo, **Filter Nodes by Centrality** (filter and find by CLC threshold),
      and the prominence distribution chart.
    - `IndexType::CLC = 13` added to the index enum; `clusteringCoefficient()`
      now builds the `discreteCLCs` distribution map for charting.

  - **Zero-weight edge display settings** (#30):
    - New **Settings → Edges → Show zero-weight edges** checkbox (default: on):
      when unchecked, zero-weight edges are silently skipped on load — no ghost
      edges, no artifacts. The **Zero valued edge color** picker is automatically
      disabled when the checkbox is off.
    - Zero-weight edge color is now **user-configurable**: the hardcoded `"blue"`
      is replaced by `initEdgeColorZero`, driven by the existing
      **Settings → Edges → Zero valued edge color** picker which was already
      present but disconnected from `edgeCreate()`.

  - **Configurable edge arrow size** (#32):
    - New **Settings → Edges → Arrow size** spinbox (range 2–20, default 6)
      lets the user control the size of arrowheads on directed edges.
    - The change applies to all edges on the canvas immediately and is
      persisted for future sessions.

### Improvements

  - **SSSP parallelisation — major performance boost for large networks** (#241, #242):
    - All shortest-path computations (distances, betweenness centrality, stress
      centrality, closeness, eccentricity, power centrality) now run concurrently
      across all available CPU cores via `QtConcurrent::blockingMap`.
    - **Phase 1** (#241): per-source SSSP scratch state (BFS stack, predecessor lists,
      dependency accumulators, distance and sigma arrays, nth-order neighbourhood map)
      was extracted from `Graph` and `GraphVertex` into a self-contained
      `PerSourceScratch` struct. Replacing per-edge `QHash` lookups with contiguous
      `QVector` index reads improved cache locality and gave an immediate 14–23%
      speedup even on a single thread.
    - **Phase 2** (#242): the source loop in `DistanceEngine::runAllSources()` is now
      distributed across all CPU cores. Each worker thread owns a `ThreadLocalState`
      holding its own `PerSourceScratch`, partial BC/SC accumulator arrays, and running
      totals for graph-wide aggregates. A single-threaded reduction step after the loop
      merges everything into graph state with zero contention. APSP write-back is
      race-free without any mutex because each source vertex is processed by exactly
      one thread.
    - **Measured speedup** (Debug build, 24-core Linux):

      | Network | Centralities | Before | After | Speedup |
      |---------|-------------|--------|-------|---------|
      | BA directed N=500 E=1219 | ON | 679 ms | 255 ms | **2.7×** |
      | N=1000 A=10000 | OFF | 28 423 ms | 3 431 ms | **8.3×** |
      | N=1000 A=10000 | ON | 47 020 ms | 5 949 ms | **7.9×** |

      Speedup scales near-linearly with core count because sources are fully
      independent once per-source scratch state is thread-local.
    - All 36 golden regression baselines pass; numeric results are bit-for-bit
      identical to the sequential implementation.

  - **Canvas rendering performance for large networks** (#180, #240):
    - The dominant bottleneck on large networks (2000+ nodes, 40000+ edges)
      was `QGraphicsScene::BspTreeIndex` (the previous default): every
      `prepareGeometryChange()` call — triggered O(E) times per rubber-band
      drag or CTRL+A — paid an O(log N) BSP tree update. Result: selection
      and drag were nearly unresponsive on large networks.
    - **Scene index now defaults to `NoIndex`**, eliminating BSP overhead
      entirely. Rubber-band drag, CTRL+A, and full-network moves are now
      fast on large networks. Memory consumption is also reduced
       since the BSP tree structure is not built.
    - Existing users are migrated automatically on first launch
      (`settingsMigration = 2`); the setting remains user-controllable via
      **Settings → Canvas → Scene index method**.
    - `QPen` and `QBrush` objects in `GraphicsEdge` and `GraphicsNode` are
      now cached and rebuilt only on property changes, avoiding per-`paint()`
      heap allocations.
    - Nine bulk visibility-toggle methods (`setNodeLabelsVisibility`,
      `setEdgeArrowSize`, `setEdgeHighlighting`, etc.) now wrap their loops
      with `viewport()->setUpdatesEnabled(false/true)`, coalescing per-item
      `update()` calls into a single viewport repaint.
    - `scene()->items()` loops replaced with direct `edgesHash`/`nodeHash`
      iteration in `setEdgeOffsetFromNode` and `setAllItemsVisibility`.
    - Hot-path `qDebug` calls removed from `handleSelectionChanged`,
      `selectedNodes`, and `selectedEdges` (fired on every selection event).

  - **UI declutter & UX improvements** (#234):
    - Removed the two "Apply" buttons from the Layout section of the Control
      Panel. All three layout comboboxes (Prominence Index, Type, Force-Directed
      Model) now apply immediately on selection change, with no extra click
      required.
    - Layout Type defaults to "None" (was "Radial") so opening the panel no
      longer implies a radial layout is pending.
    - Mutual exclusion enforced between By-Prominence-Index (Radial/Level types)
      and Force-Directed Model: selecting a force-directed model resets the Type
      to None, and vice versa.
    - Toolbar filter actions regrouped: node-filter icons sit alongside other
      node actions; edge-filter icons sit alongside edge actions.
    - Node Properties and Edge Properties toolbar actions are now
      selection-aware: nothing selected → status-bar hint; exactly one
      node/edge → single-item dialog; multiple selected → bulk-edit dialog.
    - Statistics Panel sectioned into five collapsible groups (▾/▴ toggle):
      NETWORK, SELECTION, CLICKED NODE, CLICKED EDGE, DISTRIBUTION. Each
      section collapses and expands independently.
    - In-Degree/Out-Degree rows in the Clicked Node section and
      Weight/Reciprocal rows in the Clicked Edge section auto-hide until
      a node or edge is clicked.
    - Left Control Panel wrapped in a scroll area: when the Data Table dock
      reduces available vertical space the panel scrolls rather than
      overlapping its widgets.

  - **Better feedback during long operations**: the status bar now shows a
    "Computing … Please wait…" message for every analysis and layout operation
    that can take noticeable time (centrality measures, prestige indices,
    matrix computations, structural equivalence, force-directed and
    prominence-index layouts, and more). The message is painted to the screen
    immediately, so users always know the app is working.

### Bug Fixes

  - **UCINET DL two-mode networks now load correctly** (#63): three bugs in
    `parser_dl.cpp` caused two-mode (NR × NC affiliation) files to silently
    produce wrong node counts, wrong node numbers, and misrouted labels.
    Fixed: (1) `totalNodes` is now set to `NR + NC` when two-mode is detected;
    (2) row and col nodes are created with explicit sequential numbers (1..NR
    and NR+1..NR+NC) instead of a broken auto-numbered batch; (3) `COL LABELS:`
    is recognised as an alias for `COLUMN LABELS:`. Two golden IO-roundtrip
    baselines added (`TinyDL_TwoMode_3x3_labeled`, `TinyDL_TwoMode_3x3_nolabels`).
    **Note:** UCINET two-mode files always load as a bipartite directed graph
    in SocNetV (directed edges from mode-1 row nodes to mode-2 column nodes).
    Projection to person-network or event-network is not yet supported for the
    DL format; it is tracked as a separate feature request.

  - **Galaskiewicz famous network now loads correctly** (#15): the `.2sm`
    data file was missing from `data.qrc`, so `writeFamousNetwork()` returned
    early with an empty temp file — causing "no data rows found" for all three
    import modes. Added the resource entry and removed the now-dead hardcoded
    data rows from `graph_reports.cpp`.

  - **Edge mode now follows relation switches** (#53): switching to a
    different relation now restores that relation's directed/undirected
    state. Each relation tracks its own flag in `m_relationsDirected`;
    `relationSet()` saves the departing state and restores the incoming
    one, recomputes `m_graphIsSymmetric` from actual edges, and emits
    `signalGraphDirectedChanged` so the edge-mode combo and the arrows
    action in the toolbar update without mutating any edges.

  - **Zero-weight edges: five pre-existing computation bugs fixed** (#30):
    - `outEdgesCount()` now skips weight-0 edges → **density** no longer
      overcounted.
    - `graphReciprocity()` now skips weight-0 edges, preventing a false
      `edgeExists(v2,v1)==0` match against absent reverse edges that inflated
      the reciprocated-ties count and could produce a 0/0 arc-reciprocity ratio.
    - `clusteringCoefficientLocal()` now excludes weight-0 neighbours from the
      neighbourhood *k*, keeping the k*(k−1) denominator correct.
    - BFS (`bfsSSSP`) now skips weight-0 edges so they are not traversed as valid
      1-hop connections (affected geodesic distances, reachability, and all
      BFS-derived centralities).
    - Dijkstra (`dijkstraSSSP`) now skips weight-0 edges, preventing free paths
      (`dist_w = dist_u + 0`) and a division-by-zero crash when `inverseWeights`
      is enabled (`1/0 = ∞`).

  - **Canvas: Shift+click now adds a node to the current selection** (#235):
    Shift+left-clicking a node toggles it into or out of the selection without
    clearing previously selected nodes. Qt's item-level mouse handler in
    `RubberBandDrag` mode only treats `Ctrl` as additive; the fix intercepts
    `Shift+LeftButton` in `GraphicsWidget::mousePressEvent` and calls
    `node->setSelected(!node->isSelected())` directly, bypassing Qt's
    default clear-and-select path. Shift+click on empty canvas space (rubber-
    band extension) and plain click behaviour are unchanged.

  - **DOT parser: self-contained `graph [...]` block skips next node** (#236
    follow-up): when our exporter writes `graph [label="Name"];` on a single
    line, the parser was entering multi-line netProperties mode and then
    treating the very next node declaration as the block terminator, silently
    discarding it. The skipped node was re-created with its DOT identifier as
    label ("n1" instead of "1") when the first edge statement was processed,
    producing wrong edge endpoints in the reloaded graph. Fix: only enter
    multi-line mode when `]` is absent from the `graph [` line. All three
    TinyGraphviz DOT io_roundtrip tests now show `ROUNDTRIP_EQUIV=1`.

  - **Multi-relation graph incorrectly reported as non-weighted** (#236
    follow-up): `isWeighted()` correctly scans only the current relation
    (fixed in #82). However, the io_roundtrip regression kernel queried
    `isWeighted()` after iterating all relations and restoring to relation 0,
    so a graph whose relation 0 is binary but relation 1 is weighted was
    reported as `weighted: false`. Added `Graph::isAnyRelationWeighted()`,
    which checks every relation, and updated the kernel to use it for the
    `graph.weighted` JSON field.

  - **Keyboard shortcut conflicts resolved**:
    - `Ctrl+T` (Data Table toggle) conflicted with the `Ctrl+T, Ctrl+*` prefix
      used by all four Structural Equivalence analysis actions — those sequences
      were silently unreachable on every platform. Data Table is now `Ctrl+D`.
    - `Ctrl+X, Ctrl+S` (Focus on Selection filter, WS9) duplicated the
      pre-existing `Ctrl+X, Ctrl+S` shortcut for "Selected nodes → Star"
      subgraph operation. Focus on Selection is now `Ctrl+X, Ctrl+O`.
    - `Ctrl+X, Ctrl+Q` (Query Builder filter) mapped to `⌘+Q` on macOS —
      the system-level Quit — when used as the second chord of a sequence.
      Query Builder is now `Ctrl+X, Ctrl+B`.
    - Duplicate `Ctrl+Shift+Left/Right` shortcuts removed from the rotate
      toolbar buttons (the menu actions already own those sequences).

  - **Bezier curve edges now work** (#149): the **Options → Edges → Bezier
    Curves** toggle was present but non-functional. Fixed and fully implemented:
    edges now draw as smooth quadratic arcs, arrowheads follow the curve tangent
    at each endpoint (including on reciprocated edges), the lens-shaped fill
    artifact is gone, new edges drawn while the toggle is on are born as curves,
    and the setting persists across sessions.

## [3.5] – May 8, 2026

### New Features

  - **Graph exploration filters** (WS9):
    - Focus on Node (Ego Network): hides all nodes except the selected node
      and its direct neighbors, and all non-incident edges. Available in the
      Filter menu and node right-click context menu (#211).
    - Focus on Selection: hides all nodes not in the current selection and all
      edges whose endpoints are not both selected. Action `Ctrl+X, Ctrl+S`;
      available in Filter menu and node right-click context menu (#210).
    - Restore All Nodes: restores all nodes hidden by any filter. Available in
      Filter menu and node right-click context menu.
    - Restore All Edges: re-enables all edges hidden by the weight filter.
      Action `Ctrl+E, Ctrl+R`; available in the Filter menu (#213).
    - All node-visibility filters (ego network, selection, centrality) now
      share a unified non-destructive snapshot/restore history stack — Restore
      All works across all filter types (#216).

  - **Ego-centered radial layout**: places a selected node at the canvas
    center, its 1-hop out-neighbors on an inner ring, and all remaining nodes
    on an outer ring. Available via Layout menu (`Ctrl+Alt+E`) and node
    right-click context menu (#214).

  - **Node/edge attribute system** (#224):
    - Single-key node attribute API: `Graph::vertexCustomAttributeSet()` /
      `vertexCustomAttributeRemove()`.
    - Edge custom attribute storage: `GraphVertex::m_outEdgeCustomAttributes`,
      `Graph::edgeCustomAttributesSet()` / `edgeCustomAttributes()`.
    - Edge Properties dialog (`DialogEdgeEdit`): edit label, weight, color and
      arbitrary custom key/value pairs; accessible from the toolbar and edge
      right-click context menu.
    - GraphML roundtrip for edge custom attributes: unique keys exported as
      `d2000+` `<key for="edge">` definitions; per-edge `<data>` tags written
      on save and parsed back on load.
    - Filter Nodes By Attribute: `Graph::vertexFilterByAttribute(key, value)` —
      non-destructive snapshot/restore filter; available in the Filter menu
      (`Ctrl+X, Ctrl+A`).
  - **Attribute-based filtering** (#217):
    - `FilterCondition` struct: scope (Nodes/Edges/Both), key, operator
      (`=` `≠` `>` `<` `≥` `≤` `contains`), value; `label()` for future
      filter bar chips.
    - `DialogFilterByAttribute`: scope selector, editable key combo populated
      from the graph's existing node/edge attribute keys, operator dropdown,
      free-text value field.
    - `Graph::vertexFilterByAttribute(FilterCondition)`: refactored to accept
      the full condition struct; numeric-aware comparison (tries `toDouble()`,
      falls back to lexicographic).
    - `Graph::edgeFilterByAttribute(FilterCondition)`: hides edges not
      matching the condition; uses the same snapshot/restore stack as node
      filters.
    - Filter combo added to the Control Panel (Network group) for one-click
      access to all filter actions.
    - Dedicated toolbar filter group with distinct icons for each filter action.
  - **Filter bar with chips** (#219):
    - Persistent `FilterBarWidget` strip between toolbar and canvas; hidden when
      no filter is active, auto-shows when any filter is applied.
    - Each active filter condition appears as a labelled chip (e.g.
      `Nodes: ego network`, `Edges: weight filter`, `Nodes: type = investor`).
    - ×-close on the most recently applied chip removes it and pops one entry
      from the snapshot/restore stack. Earlier chips show a disabled × with a
      tooltip explaining the order constraint.
    - "Clear all" button drains the full node filter stack and resets the edge
      filter in one click.
    - All five filter actions emit chips: centrality, ego network, selection,
      attribute (Nodes/Edges/Both), and edge weight filter.
    - Bar stays in sync when filters are removed via menu or toolbar actions.

  - **Node/edge data table dock** (#225):
    - New `GraphTableWidget` dockable panel (Ctrl+T, Options menu and Edit
      menu) with two tabs — Nodes and Edges — each backed by a
      `QAbstractTableModel` cache.
    - Node tab: fixed columns (#, Label, Visible, Shape, Size, Color) plus one
      column per custom attribute key. Label, Size, Color and custom attribute
      cells are inline-editable (double-click); #, Visible, Shape are read-only
      and rendered with a muted background.
    - Edge tab: fixed columns (Source, Target, Relation, Weight, Label, Color)
      plus custom attrs. Weight, Label, Color and custom attribute cells are
      editable; Source, Target, Relation are read-only and shaded.
    - All edits write back to the graph immediately via the Graph API.
    - Live search bar filters all columns (case-insensitive); column headers
      are sortable; a Refresh button reloads data from the current graph.
    - Panel auto-refreshes on file load and graph reset when it is open.
    - Action now has a dedicated `data_table_48px.svg` icon.

  - **Structured CSV/JSON export** (#226):
    - `TableExport::toCSV()` and `TableExport::toJSON()` free functions
      (`src/graph/io/table_export.*`) — QtCore only, no UI dependency.
    - Each tab in the Data Table dock gains **Export CSV** and **Export JSON**
      buttons; they export the currently visible (search-filtered) rows so
      what you see is what you get. Tooltip makes the scope explicit.
    - `Network → Export to other...` gains four new actions: **Nodes as CSV**,
      **Edges as CSV**, **Nodes as JSON**, **Edges as JSON** — these always
      export all rows regardless of any active search filter.
    - Status bar reports the export path on success.

  - **Structured CSV/JSON attribute import** (#227, refs #169):
    - `TableImport::fromCSV()` and `TableImport::fromJSON()` free functions
      (`src/graph/io/table_import.*`) — RFC 4180 CSV parser and JSON
      array-of-objects parser; QtCore only, no UI dependency.
    - `DialogImportAttributes`: file-browse + 8-row preview table +
      column-mapping controls. Nodes scope: **ID column** selector (node
      number or label matching). Edges scope: **Source** and **Target** column
      selectors with auto-detection of common names (`source`, `src`, `target`,
      `tgt`, `dest`). Import button is disabled until a valid file is loaded.
    - `Graph::vertexAttributesImport()` and `Graph::edgeAttributesImport()`:
      smart column routing — editable native columns (`Label`, `Size`, `Color`
      for nodes; `Weight`, `Label`, `Color` for edges) are routed to their
      proper setters; read-only native columns (`Visible`, `Shape`, `Relation`)
      are silently skipped; all other columns become custom attributes.
    - Each tab in the Data Table dock gains **Import CSV** and **Import JSON**
      buttons; the table auto-refreshes and the status bar reports the number
      of matched rows after import.
    - Enables a full lossless export→import roundtrip: re-importing an
      exported file produces no duplicate columns and no data loss.

  - **Spreadsheet-based bulk attribute editing workflow** (#232):
    - Emergent capability unlocked by combining #226 (export) and #227
      (import): export the data table to CSV or JSON, edit it freely in any
      spreadsheet tool (Excel, LibreOffice, Google Sheets), and re-import to
      update attributes in bulk. Each node/edge can carry different values —
      unlike in-app bulk operations (#228) which assign one value to many.
    - Native columns updated via their proper setters on re-import; no
      duplicate custom-attribute columns created.

### Improvements

  - Force-directed layouts improved for large graphs:
    - Fruchterman-Reingold: pre-cached adjacency (O(1) edge lookup in inner
      loop), initial random placement, early convergence detection.
    - Kamada-Kawai: canvas clamping replaces random teleport on out-of-bounds
      particles.

### Bug Fixes

  - Fixed Kamada-Kawai crash when node filters are active.
  - Fixed crash on graph reset: guard edge creation in `setEdgeVisibility`
    when the edge has already been removed (#231).
  - Fixed visibility history stack not cleared on graph clear / `initApp`.
  - Fixed custom node attribute key/id mismatch in GraphML export (#208).
  - Fixed Pajek parser: use default node shape as fallback when no Pajek
    shape keyword is present (#179).
  - Fixed `DialogClusteringHierarchical` signal/slot mismatch (#194).
  - Fixed Node Properties dialog UX issues for custom attributes (#130).
  - Fixed `graphTriadCensus()` appending stale zeros on repeated runs.

### Refactoring

  - New `Graph::vertexOutNeighborsSet()`: returns enabled 1-hop out-neighbors
    in the current relation; parametric for directed/undirected use.
  - Renamed `vertexNeighborhoodList/Set` → `vertexReciprocalNeighborsList/Set`
    to reflect that only reciprocal edges are considered.

### Testing / CI

  - New `socnetv-cli` clustering kernel v6 with golden baselines and benchmark
    coverage.
  - Aligned clustering benchmarks with CLI behavior; documented `--type`
    semantics.

### Build / Packaging

  - RPM spec fixes: conditional `Qt5Compat` BuildRequires per distro family,
    correct `qt6-qttools-devel` for Fedora, dropped redundant license/doc
    macros.

## [3.4] – March 2026

### New Features
  - Two-mode sociomatrix import: correctly handles bipartite networks in parser (#15).
  - Faithful Eades (1984) Spring Embedder implementation (#207).
  - New `layoutRandomInMemory()` replaces `layoutRandom()` in force-directed pipelines (#206).

### Bug Fixes
  - Progress dialog / Cancel (#52): comprehensive fix across all computation paths:
    - Wired Cancel into centrality, prestige, reachability, walks, matrix, report, layout, clique, and subgraph computations.
    - Fixed cancel-then-retry regression (reset canceled flag + invalidate distance cache).
    - Fixed stacked progress dialogs in multi-phase computations (KK layout, matrix functions).
    - All `write*` report functions converted to `bool` return; MW slots guarded on cancel.
    - All random network generators (`Erdos-Renyi`, `Small-World`, `Scale-Free`, `Regular`, `Lattice`, `Ring-Lattice`) fixed: bool return, cancel guards, progress max corrections.
  - Layouts:
    - Fixed division-by-zero, NaN/Inf and logic errors in Kamada-Kawai layout (#198).
    - Fixed FR simmering temperature derivation from canvas width (#199).
    - Batched `setNodePos` emissions in all force-directed layouts (#205, #206).
  - Centrality:
    - Fixed eigenvector centrality isolate reset and N==0 handling (#202).
    - Fixed Information Centrality isolate handling and degenerate cases (#201).
    - Fixed wrong vertex checked for `isIsolated` in `createMatrixAdjacencyInverse()` (#190).
    - Fixed clustering coefficient computation for directed networks (#58).
    - Fixed wrong weighted flag when switching relations (#82).
  - Parsers / IO:
    - Fixed Pajek `*Matrix` header parsing for relation labels (#188).
    - Fixed Pajek multirelational export as `*Matrix` blocks (#184).
    - Fixed quoted relation name normalization in Pajek headers (#185).
    - Fixed inline GML node/edge block parsing (#186).
    - Fixed arc doubling when loading undirected DOT graphs (#187).
    - Fixed platform-dependent `weighted=true` from uninitialized `initEdgeWeight` in DOT parser (#189).
    - Fixed `Graph::setDirected()` logic bugs.
  - Fixed lattice network edge deduplication and progress tracking.
  - Fixed version comparison in update-check (component-wise instead of integer).
  - Fixed `#133` (see commit).

### Refactoring (WS4 – IO/Parser)
  - Completed WS4: IO/Parser refactor into focused modules:
    - Extracted edgelist, adjacency, UCINET DL, DOT, GML, Pajek, GraphML parsers into separate files.
    - Introduced `IGraphParseSink` explicit mutation surface and `GraphParseSinkGraph` bridge.
    - Switched GUI and headless load paths to sink-backed parser mutations.
    - Removed legacy `Parser→Graph` signal wiring.
    - `Parser::load` and adjacency parser use `ParseConfig`.

### Toolchain / Testing
  - New `socnetv-cli` schema v5 `io_roundtrip` kernel for IO/parser regression protection.
  - Added IO roundtrip timing regression to benchmarks.
  - Expanded golden comparison suite with many new IO roundtrip cases and small deterministic test networks.
  - Added `run_io_roundtrip_shipped_datasets.sh` and `run_golden_io_roundtrip.sh` scripts.
  - Added UCINET FT5 io_roundtrip golden baselines.
  - Fixed `run_golden_compares.sh` argument parsing.
  - Fixed headless parser lifetime and signal race condition.

### i18n
  - Added `update_translations.sh` script; updated translation files.

### Build / Packaging
  - Debian packaging: switched to CMake build, series-aware Qt6 deps, added OpenGL/Vulkan/XKB build deps.
  - CMake: `.qm` files now generated via `qt_add_lrelease`.
  - Fixed Windows linker `/VERSION` for PE header.
  - Help menu now links to `socnetv.org/manual/`.

  - Many bugfixes, see: [GitHub Issues](https://github.com/socnetv/app/issues?q=is%3Aissue%20state%3Aclosed%20milestone%3A3.4).
  

## [3.3] – February 2026

  - Major internal refactor: `Graph` is now a façade/coordinator; functionality has been split into focused `src/graph/*` modules.
  - Extracted and stabilized DistanceEngine; added deterministic golden regression outputs and performance benchmark guardrails.
  - New headless regression harness `socnetv-cli` (modular kernels + schema-versioned JSON):
    - distance (v1), reachability (v2), walks_matrix (v3), prominence (v4)
    - strict JSON dump/compare mode with committed baselines.
  - New feature: filter vertices by centrality and prestige indices.
  - Fixed Pajek parsing edge cases (mixed files with overlapping *Arcs/*Edges blocks).
  - Fixed UCINET/DL import edge cases (line wrapping, diagonal handling).
  - Fixed walks computation (`walksBetween()` / walks matrix parameter issues).
  - Improved tie/link counting semantics on load (canonical ties + derived SNA links; density exposed in regression JSON).
  - UI polish: improved disabled widget styling and custom SVG checkbox/radio styling.
  - Cross-platform build & packaging fixes (Qt6/CMake, Debian packaging updates, openSUSE spec fixes, macOS arm64 linker fix).
  - Many bugfixes, see: [GitHub Issues](https://github.com/socnetv/app/issues?q=is%3Aissue%20state%3Aclosed%20milestone%3A3.3).

## [3.2] – April 2025

  - Support custom attributes (metadata) in nodes (via the Node Properties dialog).
  - Support for node labels in adjacency matrix formatted files.
  - New CMake-based build system.
  - Updated look and behavior of Filter Edges by Weight functionality.
  - Many bugfixes, see: [GitHub Issues](https://github.com/socnetv/app/issues?q=is%3Aissue%20state%3Aclosed%20milestone%3A3.2).

## [3.1] – June 2023

  - Version 3.1 released, our first Qt6-only version.
  - Improved large file loading and responsiveness with large networks (>20,000 edges).
  - Reduced memory footprint.
  - Fixed edge filtering (see issue #140).
  - Enhanced "Find Node by Index Score" dialog for more meaningful comparisons.
  - Fixed numerous bugs.
  - Improved usability and help messages.


## [3.0] – July 2021

  - Version 3.0 released for Windows, macOS, and Linux, with improved graph calculation speed and new command-line parameters.
  - First version to support hardware-accelerated (OpenGL) rendering of networks.
  - Improved Web Crawler:
    - Tests for OpenSSL support in the OS and provides user hints if OpenSSL is missing.
    - Fixed delay between requests.
  - Fixed a serious bug in weighted network centrality computations (see issue #123).
  - Note: To run SocNetV 3.0 AppImage in Fedora 34 (which uses Wayland by default), use:
    `env GDK_BACKEND=x11 ./SocNetV-3.0-dev-x86_64.AppImage`
  - OBS repositories are working again. Fedora/openSUSE packages can be downloaded from:
    [OBS Repositories](https://download.opensuse.org/repositories/home:/oxy86/)


## [2.9] – June 2021

- Version 2.9 released, bugfixes
- Version 3.0 development. To run 3.0-dev in Fedora, use:
   env GDK_BACKEND=x11  ./SocNetV-3.0-dev-x86_64.AppImage


## [2.8] – Jan 2021

- Version 2.8, with some bugfixes


## [2.7] – Dec 2020

- Version 2.6 and 2.7 release with bugfixes and new features.


## [2.5] – Feb 2019

  - Version 2.5 released with new features and bugfixes.
  - Prominence scores distribution in reports and in-app mini chart.
  - Support for custom node icons (PNG, JPEG, SVG, etc).
  - Edge dichotomization algorithm.
  - High quality theme, inspired by Material Design, for uniform look and feel of SocNetV across all OSes.
  - Support for (double) edge weights in all formats.
  - Improved export to PDF and Image (with lots of new formats).
  - Improved web crawler.
  - Lattice network generator.
  - Improved memory consumption and faster measure computations.
  - Search and select multiple nodes by their numbers, labels, or prominence scores.
  - Many bug fixes.


## [2.4] – Feb 2018

- Version 2.4 released with many new features.
- New Force-Directed Placement layout: Kamada-Kawai.
- New layout type by prominence score: Node colors.
- Less clutter in visualization due to reciprocated edges. These are now being drawn in a single line.
- Improved memory consumption during user interaction with large networks
- Improved web crawler with pattern include and exclude options
- Improved Statistics Panel.
- Performance options in Settings dialog
- Improved UCINET format support (fullmatrix two-mode and edgelist).
- New "Check for updates" procedure.
- Much improved stability. See Changelog for bugs closed.


## [2.3] – Jul 2017

- Version 2.3 released with bugfixes and new features:
- Dyad and  Actor/Ego reciprocity
- Zero-weighted edge support and zero-weighted edge color selection functionality in Settings
- Bug Closed:
 - #28 Edges with values in [-1,0) are not visible
 - #29 Settings: Negative edge colour preferences break positive edge colours 


## [2.2] – Jan 2017

- Version 2.2 released with major new features.
- Hierarchical Clustering Analysis (HCA)
- Pearson correlation coefficients
- Actor Similarities
- Tie profile dissimilarities
- Maximal clique census
- New network symmetrization methods: Strong Ties, Cocitation
- Multi-relational data read and write in GraphML
- GML format support
- Support for EdgeLists with labels
- Support for Pajek multirelational directed networks
- Adjacency matrix plotting
- Better reports (in HTML with JS)
- Improved performance and GUI

## [2.1] – Sep 2016

- Version 2.1 released with a few new features but lots of bug fixes.
  This version brings a new algorithm for d-regular random network generation,
  and also a nice new dialog to control it.
  See ChangeLog for a complete log of new features and bugfixes.
- Version 2.0 released with major code overhaul, new GUI layout and lots of bugfixes and improvements.
  The new version brings stability, great performance boost, and nice new features such as separate modes
  for graphs and digraphs, permanent settings/preferences functionality, edge labeling, recent files, 
  keyboard shortcuts, etc. Also there are improvements in Force-Directed layouts, i.e. Fructherman-Reingold.
  See ChangeLog for a complete overview of the new features.
- The SocNetV Manual is now build with Doxygen and it is available at http://socnetv.sf.net/documentation

## [1.9] – June 2015

- Version 1.9 released with lots of bugfixes and a faster matrix inverse routine using LU decomposition. 
  Also Information Centrality is greatly improved in terms of computation speed.
  PageRank Prestige algorithm corrected to compute PR using the correct formula. The initial PR score 
  of each node is now 1/N.
  Bugs closed:
    #1463069 wrong average distance when there are isolates 
    #1365037 certain sparse matrices crash socnetv on invertMatrix method 
    #1365582 centralityInformation() is slow when network N>100 
    #1463095 edge filter works but the user cannot undo 
    #1464422 wrong pagerank results 
    #1464430 socnetv refuses to read pajek files not starting with *Network 
    #1465774 edges do not always follow relations 
    #1463082 edge color change is not taking place 
    #1464418 socnetv crashes on pagerank computation on isolated nodes 

- Version 1.8 released with the following new features: 
  New clique census routine to compute maximal cliques with up to 4 vertices.
  New Scale-free random generation methods. Improved Erdos-Renyi generation to include G(n,M) model. 
  Fixed bug in Clustering Coefficient - SocNetV now computes CluCof correctly in all cases.
  New improved dialogs for easy random network generation (Scale-free, Erdos-Renyi, and Small-World)
  Fixed bug in Node Properties dialog. It is now populated with current node settings.

## [1.7] – May 2015

- Version 1.7 released. New node group select/edit functionality and file previewer supporting  different codecs
- Version 1.6 released. New and improved web crawler functionality. See Changelog for more.

## [1.5] – Oct 2014

- Version 1.5 released. First version with dijkstra algorithm for the SSSP in weighted nets. See Changelog for more.

## [1.4] – Sep 2014

- Version 1.4 released. Brought new layout type (nodal size by prominence index), edgelist1 UCINET format import method and many bugfixes.

## [1.3] – Aug 2014

- Version 1.3 released.
- First time SocNetV works with multigraphs 

## [1.2] – Aug 2014

- Version 1.2 released. It features a major GUI overhaul and brings in a new "prominence indices" conceptualization based on Wasserman & Faust. 
  In general, Centrality indices focus on outLinks (choices given) while Prestige indices consider inLinks (choices received).
  Added 3 Prestige indices (Degree, Proximity and PageRank), new reachability measures (Walks, Connectedness, and Reachability Matrix) and fixed a slew of bugs in indices calculation. 
  All algorithms are now tested to report 100% correct results.
- Version 1.1 released with major bug fixes. See ChangeLog.
- First time distribution of a disk image for installation in Mac OS X

## [1.0] – Feb 2014

- Version 1.0 released, starting a new 1.x series based on Qt5. The 0.x series is no longer maintained. Please upgrade :)
- PageRank calculation and layout 
- SRS Documentation by Vagelis Motesnitsalis

## July 2013

- Moved project code to git/BB
- Started development for Qt5

## Oct 2010

- Version 0.90 released
- New Power & Information Centralities

## Jan 2010

- Version 0.80
- New List import feature
- New Triad Census feature
- Various Bug Fixes

## June 2009

- Version 0.70
- First web crawler implementation 

## May 2009

- Version 0.6 (release)
- GraphML becomes native SocNetV load format

## Feb 2009

- Version 0.51 (bugfix release)
- Version 0.50 (released)
- Small world creation
- Clustering coefficient
- Exporting to PDF
- Printing works OK.

## Jan 2009

- Version 0.49 (released)
- Ubuntu repository created. 

## Sep 2008

- New logo
- New openSUSE package repo.
- Version 0.48 released
- Version 0.47 released
- Version 0.46 released.
  Lots of bugfixes.
  New features:
  - Node sizes may reflect degree.

## Aug 2008

- New Debian Package
- Version 0.45 released. 
  New features:
  - GraphML initial support.
  - New man page and updated online documentation.
  - HtmlViewer renders online help with the help of QtWebKit (openSUSE: libQtWebKit-devel)
  - New widget for network rotation.
  - New widget for zooming replaces the old one.
  - Nodes may have 4 different shapes: circles, diamonds, triangles, boxes and ellipses are supported.
  - There was a bug in Qt 4.3 QGraphicsView causing redraw delays. Is fixed in Qt 4.4 :)
  - Cosmetic changes, i.e. new icons, new layout for the left dock.
  - Code clean-up in MainWindows Class and Matrix. 
  - Deleted obsolete members and functions such as nodeExists(), mousePosGW(), Dijkstra, etc. 
  - Bug-fixes on loading Pajek networks and layout algorithm.

## May 2008

- Version 0.44 released one year after v.0.43.
  New features: 
	Ported to Qt4: Code rewritten almost from scratch.
	Splitted MainWindow/GUI from algorithms via a new Graph Class. 
	Improved GUI with docks.
	Network zooming via mouse wheel.
	Spring Embedder: Dynamic network reallocation
	Thread support.
	Much faster calculation of distances and centralities (BFS/dijkstra).
	Betweenness centrality now is much more efficiently calculated. 
	Changed license to GPL3
	Layout in circles and levels by centrality.
	Better graphics and antialiasing (disabled - enable by pressing F8).
	New centrality index: Eccentricity.
	

## Sep 2006

- version 0.43 released with new layout features.

## June 2006

- version 0.42 released with updated help files.

## May 2006

- Did some work on the webpages at http://socnetv.org. Hope it is better now.

## March 2006

- version 0.41 released. 


## February 2006

- version 0.40 released. Efforts to be a pretty trustworthy release.
- sourceforge project downloads are more than enough daily, but there is no feedback yet for versions 0.38 and 0.39.
- version 0.39 released. Somewhat rushed release.
- constant changes in the homepage. 
- updated links in www.insna.org 


## January 2006

- version 0.38 released after one year of silence.
- The project moved to sourceforge.net
- The homepage is https://socnetv.org