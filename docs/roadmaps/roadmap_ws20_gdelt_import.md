# GDELT Import (WS20)

## Goal

Build networks from the GDELT open news dataset (https://www.gdeltproject.org): co-mention
networks of people, organizations, themes or locations from the Global Knowledge Graph (GKG), and
actor-to-actor event networks from the Event Database. Raw data files only; no query API.

A co-mention network represents patterns of media representation, not direct relationships or
interactions between the actors. The dialog and the documentation must say so.

## Status

**In progress (started 2026-12-12).** P1 (headless core), P2 (GUI) and P3 (event networks) are
implemented; P4 and E are not started. Scoping and feasibility checked against the live feeds (2026-12-11).

P1 and P2 steps:

| Step | Content | State |
|------|---------|-------|
| 1 | Bundled miniz 3.1.2 (`src/3rdparty/miniz/`), `USE_SYSTEM_MINIZ` option, `GdeltZip::extractDataFile()` | done |
| 2 | GKG parser (`FileType::GDELT_GKG = 10`, `parser_gdelt_gkg.cpp`), co-mention builder `GdeltGkg::CoMentionBuilder`, options (`--gdelt-entity`, `--gdelt-min-weight`, `--gdelt-max-entities`) | done |
| 2b | Edge tone: mean article tone per tie as the edge attribute `avg_tone` | done |
| 3 | `gdelt` CLI kernel (schema v11): parser fixture plus zip fixtures, independently verified baselines | done |
| P2.1 | `GdeltFeed`: slot names, URLs and index parsing (pure functions), golden-covered | done |
| P2.2 | Several files in one build (`Options::additionalFiles`), tone coloring (`Options::colorByTone`), `--gdelt-add-file`, `--gdelt-color-by-tone`, golden-covered | done |
| P2.3 | `GdeltFetcher`: parallel download with 404 and error retries, cancel, latest-slot lookup; macOS curl fallback for TLS 1.3 | done |
| P2.4 | `DialogGdeltImport`, Network menu and Auto Create entries, download-then-load flow, derived-network handling in `Graph::graphFileLoaded` and `slotNetworkFileLoaded` | done |
| P2.5 | Interactive-script commands `gdelt-import` and `gdelt-open`, `SOCNETV_GDELT_BASE_URL` override; manual GUI testing | done |
| P2.6 | Docs: CHANGELOG, CLI regression doc, website manual (written, not yet committed in the website repository) | done |
| P3.1 | `GdeltEvents::NetworkBuilder`, `FileType::GDELT_EVENTS = 11`, `parser_gdelt_events.cpp`, options on `Graph` and the headless loader | done |
| P3.2 | `gdelt` kernel `-f 11`, CLI options, synthetic fixtures, 15 baselines, independent verification | done |
| P3.3 | Dialog network type with event options and tooltips, `GdeltFeed::Table`, fetcher table kind, `gdelt-events-import` / `gdelt-events-open` | done |
| P3.4 | Docs: CHANGELOG, CLI regression doc, this file, website manual (not committed until a release) | done |

## Scope

| Phase | Content | Depends on |
|-------|---------|------------|
| P1 | Headless core: zip reading, GKG parser, co-mention builder, CLI kernel, frozen fixture | - |
| P2 | GUI: Network menu entry, dialog, background download with progress, cancel, size warning | P1 |
| P3 | Event Database importer: actor1 -> actor2 directed network, CAMEO codes, Goldstein scale as signed weight (done) | P1 |
| P4 | Bipartite article <-> entity network, alongside the one-mode projection | P1 |
| E (deferred) | One network per time slice (day/week) | #222, #25 |

Out of scope: the DOC 2.0 search API, the Mentions table, GCAM emotion dimensions, full article
text (GDELT does not archive it), entity-name disambiguation across spelling variants.

## Verified facts about the data (2026-12-11)

- **Feeds.** `https://data.gdeltproject.org/gdeltv2/lastupdate.txt` lists the newest 15-minute
  files: `export` (events), `mentions`, `gkg`. The main feed is English only. Machine-translated
  coverage is a separate feed, `lastupdate-translation.txt`, with `*.translation.*` files.
  Plain `http://` URLs in the index redirect (301) to `https://`; use `https://`.
- **Availability.** The index can list a file before it is downloadable (HTTP 404 observed twice
  on a listed translation file; the same URLs returned 200 later). The fetcher must retry later
  and treat a persistent 404 as "slot not available", not as an error that aborts a multi-file
  fetch.
- **Size.** One GKG file: about 6.4 MB zipped, 19.7 MB unzipped, about 1,500 articles (main
  feed). A day is 96 files, roughly 600 MB zipped. The translation GKG file is about 10 MB zipped.
- **GKG format.** Tab-separated, 27 columns, no header, one article per row. 0-based columns used
  here: 0 record id, 1 date, 3 source name, 4 document URL, 8 V2 themes, 10 V2 locations,
  12 V2 persons, 14 V2 organizations, 15 tone (first value = average tone), 25 translation info.
  Entity lists are `;`-separated; each V2 entry is `name,charOffset`.
- **Throttling.** The DOC API answered HTTP 429 on the first request and is reported to block
  even well-paced clients. The raw files were not throttled.
- **Co-mention sample.** One 15-minute main-feed file gave 1,537 articles, 852 with two or more
  persons, 3,039 distinct person names, 11,630 co-mention edges (1,246 with weight >= 2). The
  entity extractor tags some places as persons (e.g. city names); the cleaning controls below
  exist for this.
- **License.** The GDELT Project (https://www.gdeltproject.org/about.html, "Terms of Use")
  allows unlimited, unrestricted academic, commercial and governmental use without fee, and
  redistribution in any form, provided that "any use or redistribution of the data must include a
  citation to the GDELT Project and a link to this website (https://www.gdeltproject.org/)".
  GDELT Cloud is a separate service with separate terms and is not used.

## Design

### Layering

Follows the existing boundaries:

- **Pure compute (QtCore only), `src/graph/io/gdelt/`:** GKG row parser, entity extraction,
  co-mention accumulation, node/edge emission through `IGraphParseSink`. No network, no widgets.
- **Transport (QtNetwork), separate class:** reads the feed index, downloads files, retries,
  hands raw bytes to the zip reader. Same pattern as the web crawler.
- **UI (MainWindow dialog):** collects options, dispatches the work off the GUI thread,
  progress and cancel per WS15.

### Parser route

The co-mention builder is wired as a new file format (`FileType`, `parser_gdelt_gkg.cpp`,
`Parser::load()` dispatch), following "Adding a new format" in `README_DEVELOPER_NOTES.md`.
The downloader's job is then only to fetch and unzip into the same parser input, and the same
code serves a local `.gkg.csv` file in both GUI and CLI. Options (entity type, minimum edge
weight, entity cap per article) reach the parser through a small options struct, not through
extra positional arguments. **Assumption to validate:** `Parser::load()` and
`loadGraphHeadless()` take an explicit option list today; the options struct needs a clean
plumbing path through both.

### Network definition (co-mention, P1)

- Nodes: distinct entity names of the chosen type. Names are trimmed; no case folding or
  alias merging beyond that. Number nodes deterministically (descending mention count, then
  name) so output is reproducible.
- Edge: undirected, weight = number of distinct articles in which both entities appear.
- Per article, an entity is counted once. Articles with more than N entities (default 40) are
  skipped and the skipped count is reported, since one very long list creates N^2/2 edges.
- Minimum edge weight applied at build time to bound size.
- Nodes are the entities with at least one tie that survives the minimum weight; entities
  that only appear alone in articles (or only in ties below the minimum) are not created.
- Node attribute: article count (`articles`).
- Edge attribute `avg_tone`: mean article tone of the tie (see Edge tone below).
- Articles listed in more than one file (same document URL) are counted once. Checked on two
  consecutive real files: no URL appeared in both, and none repeated within a file, so the rule
  only matters for overlapping downloads.
- Input accepts the unzipped text or the `.zip` as published (detected by the `PK\x03\x04`
  signature). The first non-empty line must have 27 columns, otherwise the load fails; later
  short lines are counted and skipped.
- The network name carries the citation: "GDELT co-mention network of <entity> (source: The
  GDELT Project, https://www.gdeltproject.org/)".

### Edge tone

GKG column 15 holds seven comma-separated numbers; the first is the article's average tone
(roughly -10 to +10 in practice, range -100 to +100). For a tie, the tone of interest is the mean
over the articles that mention both entities.

How it reaches the network, among the options the file formats and UI already offer:

- **Edge custom attribute `avg_tone` (chosen).** `createEdge()` already accepts per-edge custom
  attributes; they are saved to GraphML, shown and edited in the edge dialog, and the existing
  "filter edges by attribute" command works on them (e.g. keep only ties with `avg_tone < -2`).
  It keeps the number, not a rendering of it.
- **Edge label (rejected as the carrier).** A label is display text. It would not be numeric for
  filters or export, and it competes with the weight shown on the canvas.
- **Edge color (view option only).** Color loses the value (a handful of bins) and is a
  styling choice that other commands overwrite. As an optional "color ties by tone" setting in the
  import dialog (`Options::colorByTone`, implemented in P2), using a diverging scale, it helps
  reading the map; the attribute stays the data.

Implemented as the edge attribute `avg_tone`, written with 3 decimals (exact binary ties round
half up). Each pair accumulates the tone sum and the count of articles with a usable tone, where
usable means the first value of the tone field is a finite number. An article with an empty or
non-numeric tone still counts toward the weight but not the mean (`Stats::articlesWithoutTone`).
A tie none of whose articles has a usable tone gets no attribute. Summation follows file order,
so the result is reproducible.

The attribute is stored on both arcs of the undirected tie. This needed the #313 fix: before it,
`Graph::edgeCreate()` stored attributes on one arc only, and the GraphML writer and the edge
filter read the other.

Verification: the synthetic fixture has tones chosen for hand-checkable means (for example
Bob-Carol: articles with tone -4, -1 and 5 give 0.000; Alice-Bob: -4, 2 and 5 plus one article
with an empty tone give 1.000; Frank-Grace: its only article has a non-numeric tone, so no
attribute). The duplicate-URL row carries a tone of 50 that must not count. The independent
script recomputes every tie's mean from the raw file and, read back through the `io_roundtrip`
kernel, matches on all 8 option combinations, on the fixture and on a real 19.7 MB 15-minute file
(11,630 ties in the default case, every tone equal).

In the fixture, GKG column 15 is `V2Tone`: seven comma-separated numbers. Only the first
(tone = positive score minus negative score) is used; the others are positive score, negative
score, polarity, activity reference density, self/group reference density and word count.

### Zip reading

GDELT files are `.zip` only. Decision: vendor miniz (zip reader only) under
`src/3rdparty/miniz/`, with:

1. Pinned version recorded in the docs; upstream security status checked before pinning.
2. A CMake option `USE_SYSTEM_MINIZ` so downstream packagers can link their own copy.
3. Defensive extraction: the single entry is inflated into memory with a hard size cap, the entry
   name is never used as a path, and size/CRC are verified.

The license notice is added to the project's license documentation, and `socnetv.pro` (qmake)
gets the same source entries as CMake.

### Citation

SocNetV neither includes nor redistributes GDELT data; it provides the means for users to build
networks from it. The citation is still shown wherever a user obtains or keeps GDELT-derived data:

1. **Import dialog (P2):** a visible line before anything is fetched, e.g. "Data: the GDELT
   Project, https://www.gdeltproject.org/. Cite GDELT when you publish results based on it."
2. **Network name (P1, parser):** the name of every network built from GDELT data carries the
   source, so a saved file keeps it (the graph stores only a name, no free-text description).
3. **Website manual (P2):** the GDELT import page and the license/third-party page.

### Language selection (P2)

Feed dropdown: English (main feed) / Translated (65 languages) / Both. A filter on a specific
source language is deferred until the translation-info field format is confirmed on real data
(it is expected to carry a `srclc:<code>` marker; unverified).

### Window size

No hard cap. The dialog shows an estimate (files x approximate size) and, above 100 MB, shows a
warning and asks for confirmation before starting. Cancel works during the download (the fetcher
aborts and removes the partial files). The parser also checks a cancel flag between files
(`Graph::gdeltBuildCancel()`), but the GUI offers no cancel for the build phase after the download
(it takes seconds), and nothing is checked inside a file's parse loop; the WS15 progress and
cancel pattern is not applied here.

## Testing

- No live network in regression runs. A new CLI kernel (`gdelt`, next schema number) loads a
  committed fixture file through the parser and dumps a deterministic JSON signature (node count,
  edge count, per-node article counts, per-edge weights, skipped-article count). Wired into
  `scripts/run_golden_compares.sh`.
- **Fixture:** a small hand-built GKG file whose expected network can be derived by hand and
  covers each rule above (duplicate entity in one article, oversized article, repeated URL,
  empty fields, name containing a comma). A trimmed real sample is added only after the
  redistribution wording is confirmed.
- **Independent verification:** expected node/edge/weight values recomputed by a from-scratch
  script that reads the fixture directly, and cross-checked with a second implementation in an
  outside analysis environment, before the baseline is committed.
- Zip reader (`GdeltZip`): no separate test program. The `gdelt` kernel also runs committed small
  `.zip` fixtures through `GdeltZip::extractDataFile()` (valid, truncated, bad CRC, two entries,
  encrypted flag, declared size above the cap) and records the status of each in its JSON, so the
  same golden run covers both the zip layer and the parser. The decompression-bomb case is covered
  by the declared-size fixture rather than a large committed file.
- Real data (not committed, pending the redistribution wording): one real 15-minute file
  (`https://data.gdeltproject.org/gdeltv2/20261211181500.gkg.csv.zip`, 6,406,197 bytes, MD5
  `0682052cec4a5bf98cf4fb95de644b42`) was run through `socnetv-cli -f 10` and matched the
  independent script on all entity types and option combinations (default persons: 2,660 nodes,
  11,630 ties; with minimum weight 2: 435 nodes, 1,246 ties). Repeat this by hand after changing
  the builder.
- Fetcher/dialog (P2): driven through `--interactive-script` against the real app, with a local
  test server standing in for the feed so runs do not depend on GDELT availability (see the P2
  design section for what was checked).

## P2 design (approved)

- **Menu:** Network menu, "Create from GDELT..." placed just before "Create Random Network".
- **Download:** `GdeltFetcher` (QtNetwork, no widgets) downloads each slot's zip to a temporary
  directory, two at a time, over HTTPS with redirects, a 60 s transfer timeout and a generic
  `SocNetV/<version>` User-Agent. A 404 is retried a few times, then reported as "slot not
  available" without failing the whole fetch. Cancel aborts and removes the directory.
- **Build:** the parser thread reads the files through `Options::additionalFiles` into one
  `CoMentionBuilder`; memory is the builder's state only. It checks a cancel flag between files.
- **Dialog:** source (English / Translated / Both), window (start in UTC, number of 15-minute
  slots, "Latest" button reading `lastupdate.txt`; default the latest 4 slots), entity type,
  minimum tie weight, per-article cap, "Color ties by tone" (red = negative, blue = positive,
  saturated at +-5), an "Open local GKG file(s)" alternative, an estimate "N slots, about X MB"
  with a warning above about 100 MB (a warning only), the citation line with a link, progress and
  cancel. Last choices are remembered.
- **Names:** slot files are named `<YYYYMMDDHHMMSS>.gkg.csv.zip` (English) and
  `<YYYYMMDDHHMMSS>.translation.gkg.csv.zip` (translated), UTC, every 15 minutes. Names off the grid
  return 404. Sizes vary a lot (1.8 to 14.7 MB observed), so the estimate is rough.
  `masterfilelist.txt` is 130 MB and is not used.
- **TLS (macOS):** `data.gdeltproject.org` accepts TLS 1.3 only, and Qt's macOS backend (Secure
  Transport, Qt 6.10.1) has no TLS 1.3, so a request fails with an SSL handshake error (-9836).
  On macOS only, such a request is repeated with `/usr/bin/curl` (a `QProcess`; progress from the
  file size on disk), and the rest of the fetcher's requests go straight to curl. No other error
  uses curl. When curl is unavailable the failure reason is shown, with a hint to download the
  files in a browser and open them from disk. Windows and Linux were not tested against GDELT.
- **Testing:** the fetcher and dialog are driven through `--interactive-script` with the
  commands `gdelt-import` and `gdelt-open` and a base-URL override (`SOCNETV_GDELT_BASE_URL`, for
  tests) pointing at a local HTTP server that serves the synthetic zips under slot names, one slot
  deliberately missing. The curl path was checked against a local TLS 1.3-only HTTPS server and
  against the real feed (one slot: 416 nodes, 1,503 ties at minimum weight 2). The fetcher and
  dialog have no automated regression test; they were checked by hand.

## Event networks (P3)

### Definition

- **Source:** the events file of a slot (`<ts>.export.CSV.zip`, `<ts>.translation.export.CSV.zip`),
  61 tab-separated columns, no header. Columns used (0-based): 0 GlobalEventID, 5/6/7/12 Actor1
  code/name/country/type1, 15/16/17/22 Actor2, 25 IsRootEvent, 29 QuadClass, 30 GoldsteinScale,
  31 NumMentions, 34 AvgTone. The mentions table is not used; NumMentions comes from the events file.
- **Nodes:** actor codes (CAMEO: `USA`, `GOV`, `USAGOV`, ...). Label = code. Attributes `events`,
  `name` (the most frequent name; ties go to the smaller string), `country`, `type`. "Country level"
  uses the actor country columns instead and drops events without a country. Events with no actor on
  one side, and events with the same actor on both sides, make no tie (counted in the stats).
- **Ties:** one per ordered pair (Actor1 -> Actor2), aggregating the events. The undirected option
  merges both directions (events summed, means over all events). Attributes `events`, `mentions`
  (sum of NumMentions), `avg_goldstein`, `avg_tone`, each with 3 decimals.
- **Weight:** the number of events (default) or the mean Goldstein score (signed).
- **Filters:** event class (all; cooperation = quad class 1-2; conflict = 3-4), root events only,
  minimum events per tie. An event ID in more than one file counts once (first wins).
- **Coloring:** optional, from the mean Goldstein score, red (conflict) to blue (cooperation),
  saturated at +-5 (the same scale function as tone).

### Edge direction (documented in the dialog, its tooltips and the manual)

A -> B means A is the actor who acts (the subject of the report, Actor1) and B the actor the action
is directed at (Actor2). It is meaningful for one-sided actions (criticize, threaten, aid, sanction,
attack). For mutual events (meetings, negotiations, joint statements) the order mostly follows the
wording of the report and carries little information: in a real file, 88 of 96 "consult" pairs
also exist in reverse. A -> B does not mean influence or power. The actors are CAMEO categories
(countries, roles, organizations), not named individuals.

### Findings during P3

- **Zero-weight ties.** Many real events have a Goldstein score of exactly 0 (29 of 276 ties in the
  real file have a mean of 0). With the Goldstein weight those become weight-0 edges. `Graph::edgeCreate`
  skips weight-0 edges unless "show zero-weight edges" is on (the GUI default); they are not counted
  as ties (`TIES_GRAPH`) and take the zero-weight edge color. The dialog tooltip and the manual say so.
- **Uninitialized setting.** `Graph::initShowZeroWeightEdges` had no initial value in the
  constructor and is only set from the GUI settings, so a headless run read an indeterminate value.
  It now defaults to false; the GUI still sets it from the settings (default on) and the CLI sets it
  explicitly for `-f 11`.
- **Progress dialog crash.** `QProgressDialog::setValue()` runs the event loop and then reads its own
  progress bar. A download finishing inside that window deleted the dialog, and Qt read freed memory
  (SIGSEGV in `QProgressBar::maximum()`, seen in the macOS build). The progress callback now skips
  nested updates and the dialog is deleted only after `setValue()` returns. The crash was not
  reproduced locally; a multi-file download in the GUI no longer crashes.

### Testing

Same method as the co-mention network: committed synthetic fixtures, golden baselines, an independent
script (shared nothing with SocNetV) matching all 15 baselines and a real 939-event file in seven
option combinations, and negative controls. The GUI path was driven with `gdelt-events-import` and
`gdelt-events-open` against a local server serving the slot-named zips (12 nodes and 9 arcs for the
two-slot window, the same as the `multi_slot_window` baseline) and matched the CLI for the country,
undirected, Goldstein and conflict cases.

## Documentation

The SocNetV manual on the website (`src/content/docs/manual/` in the website repository) describes
the import: `generate.mdx` (menu path, dialog options, what a co-mention network means and does
not mean, the event network and how to read its arcs, size and missing-file behavior, the macOS
download note, the citation), `cli.mdx` (`-f 10`, `-f 11`, the `gdelt` kernel and its options) and
`interactive-script.mdx` (`gdelt-import`, `gdelt-open`, `gdelt-events-import`, `gdelt-events-open`). The pages are written; they are committed in the website repository separately from
this one. The repository docs: `CHANGELOG.md`, `docs/SOCNETV_CLI_REGRESSION_TOOL.md` and
`docs/SOCNETV_INTERACTIVE_SCRIPT.md`.

## Open items

- Translation-info field format and per-language filtering (deferred until checked on real data).
- Cancel for the build phase after the download, and progress inside a file (WS15 pattern).
- Windows and Linux: the download path was not tested against the real feed; the Windows build
  with the GUI code was not run by hand.
- macOS downloads go through the system `curl`; a native implementation (`NSURLSession`) or an
  OpenSSL-enabled Qt would remove that dependency.
- No automated test for the fetcher and dialog (checked by hand and by scripted runs).
- Event networks with the Goldstein weight are signed; the WS18 signed-network guards decide which
  analyses are meaningful on them (check before recommending any).

## Related

- Two-mode import and projections: `roadmap_ws17_bipartite_analysis.md` (P4 can use node
  color/shape for the two sets, as the `.2sm` import does, without waiting for the persistent
  partition model).
- Signed weights: `roadmap_ws18_signed_network_analysis.md` (P3).
- Cancellation/progress: `roadmap_ws15_cancellation_progress_unification.md`.
- Temporal slices: #222, #25 (`roadmap_ws9_graph_exploration.md`).
