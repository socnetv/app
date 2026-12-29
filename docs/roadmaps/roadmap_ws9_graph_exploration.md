# Roadmap: Graph Exploration (WS9)

## Goal

Evolve SocNetV from a visualization-focused application into a full graph exploration and data
workflow platform: non-destructive filtering, structural/attribute queries, subgraph extraction,
and structured (table/CSV/JSON) data workflows.

## Status

Core delivered (v3.5–v3.6): all three feature tracks below shipped. Debt backlog (#245, #229,
#222, #25, #57) still open — see What Remains Open. Current filter-layer architecture lives in
[`README_DEVELOPER_NOTES.md`](../README_DEVELOPER_NOTES.md)'s "Filter Layer" section, not here.

## What WS9 Delivered

- **Feature 1 — Visualization & decluttering** (#209) — focus-on-selection, ego networks (k=1),
  edge filtering by weight, non-destructive restore, ego-centered radial layout, color-by-metric
  (Clustering Coefficient added as a full prominence index).
- **Feature 2 — Filtering & subgraphs** (#215) — attribute-based filtering (`FilterCondition`), a
  persistent chip-based filter bar with arbitrary chip removal via a replay stack (`FilterSpec`), a
  visual query builder (`GraphQuery`, AND-only), subgraph extraction
  (`Graph::subgraphExtract()`/`subgraphExtractFromSelection()`) and export to all 7 supported
  formats.
- **Feature 3 — Data workflows** (#223) — attribute editing UI, a live-search node/edge table dock
  (`NodeTableModel`/`EdgeTableModel`/`GraphTableWidget`), CSV/JSON export and import
  (`TableExport`/`TableImport`, `src/graph/io/`) with column-mapping, and bulk editing
  (`DialogBulkEdit`) across canvas-selection/filtered/multi-row-table target sets.

## Known Gaps

- Bulk-edit operations (Feature 3) bypass the undo stack — tracked under
  [WS13](roadmap_ws13_undo_redo.md) (#31).
- Arbitrary chip removal doesn't cover selection/ego/centrality filters — those don't store enough
  in `FilterSpec` to replay after removal (needs either #31 structural undo or per-type parameter
  storage).

## What Remains Open

- **Persistent named subgraphs + tab-based multi-graph UI** (#245) — switch between multiple named
  derived views without reloading. Blocked on the tab UI, a significant infrastructure investment;
  not started.
- **Query Builder OR logic** and a **text-based query DSL** — `GraphQuery` is AND-only today.
- **Community-based node coloring** (#258) — shipped in 3.9 as Layout > Node Color by Community, on the
  Louvain engine of WS11 (see `roadmap_ws11_algorithm_additions.md`). **Edge bundling** (#259) — deferred,
  its own rendering effort independent of WS9.
- **In-app derived fields / normalization / type coercion** — deferred; the CSV/JSON roundtrip
  workflow already covers this via external spreadsheet tools.
- **Temporal data** (#222, general case #25) — `FilterCondition`'s `Lte`/`Gte` operators already
  support date-range queries once attributes carry typed dates; the timeline/animation layer is
  what's missing.
- **Attribute inspector panel / persistent filter panel** as real docked widgets (currently
  dialog-driven) — deferred until WS7's MainWindow decomposition is underway.
- **Node removal in multirelational networks** (#57) — done (3.9). All relations share one vertex set, so a
  node is removed from every relation: `Graph::vertexRemove()` erases its ties in all relations
  (`GraphVertex::removeOutEdge/removeInEdge(..., allRelations)`) and what the other vertices keep about it
  (`forgetNeighbor()`), and drops its `vpos` entry (it used to keep pointing at the vertex that took its slot,
  so `vertexExists()` still found a removed node). Edit > Remove Node asks for a confirmation when there is
  more than one relation. Checked by `--check-formats` and by script `remove-node` on a 3-relation network.
