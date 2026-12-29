#!/usr/bin/env bash
# run_golden_compares.sh — SocNetV CLI golden regression harness
#
# Runs all registered kernel cases and compares their output against
# committed JSON baseline files. Exits non-zero if any case fails.
#
# Usage:
#   ./scripts/run_golden_compares.sh
#   SOCNETV_CLI=./build/socnetv-cli ./scripts/run_golden_compares.sh
#
# Kernels covered:
#   v1  distance      — DistanceEngine + geodesic centralities
#   v2  reachability  — reachability matrix (R(i,j) = 1 if finite geodesic)
#   v3  walks_matrix  — walks matrix A^K
#   v4  prominence    — all node-level centrality + prestige indices
#   v5  io_roundtrip  — load → export → reload signature comparison
#                       (export skipped for formats without exporter;
#                        baseline locks in the skipped outcome too)
#   v6  clustering    — clustering coefficient + triad census + clique census
#   v7  connectivity  — weakly/strongly connected components count + per-node component IDs
#   v8  matrix        — raw contents of every Matrix-producing operation (adjacency,
#                        inverse, distances, similarity, reachability, walks, cliques)
#   v9  vertex_connectivity — local (Menger's theorem/max-flow) or global (pairwise-minimum)
#                        vertex connectivity
#   v11 gdelt         — GDELT GKG co-mention network (-f 10), build statistics, and the outcome
#                        of the GDELT zip reader on the fixtures in src/data/gdelt_zip/
#   v13 community    — Louvain communities (the members of each, and the modularity), by tie weights
#                        or not and at a given resolution; a network with negative weights is refused
#   v12 format_detect — what the file format detection finds in the 85 files of src/data/, in byte and
#                        text cases built in memory, in run-time variants of every file (byte order
#                        marks, UTF-16/32, line endings, swapped extensions) and on every prefix of
#                        every file plus random bytes
#
# Baselines:
#   src/tools/baselines/distance/     (v1)
#   src/tools/baselines/reachability/ (v2)
#   src/tools/baselines/walks/        (v3)
#   src/tools/baselines/prominence/   (v4)
#   src/tools/baselines/io_roundtrip/ (v5)
#   src/tools/baselines/clustering/   (v6)
#   src/tools/baselines/connectivity/ (v7)
#   src/tools/baselines/matrix/       (v8)
#   src/tools/baselines/vertex_connectivity/ (v9)
#   src/tools/baselines/gdelt/        (v11)
#   src/tools/baselines/format_detect/ (v12)
#   src/tools/baselines/community/    (v13)
#
# To add a new case:
#   1. Run socnetv-cli --kernel <k> ... --dump-json <baseline.json>
#   2. Commit the baseline JSON
#   3. Add a run_case_<k> call below in the appropriate section
#
# To regenerate every registered baseline after a deliberate semantic fix:
#   ./scripts/run_golden_compares.sh --update
#   Review the diff, then commit the updated JSON files.
#   Never regenerate baselines to silence a real regression.
set -uo pipefail

UPDATE=0
for arg in "$@"; do
  case "$arg" in
    --update) UPDATE=1 ;;
    -h|--help)
      echo "Usage: $0 [--update]"
      echo "  --update  Dump fresh JSON over every registered baseline instead of comparing."
      exit 0
      ;;
    *)
      echo "[ERROR] Unknown arg: $arg" >&2
      exit 2
      ;;
  esac
done

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_TYPE="${BUILD_TYPE:-Debug}"  # Debug|Release (hint only)

# shellcheck source=/dev/null
. "$ROOT_DIR/scripts/lib/find_socnetv_cli.sh"

if [[ -n "${SOCNETV_CLI:-}" ]]; then
  CLI="$SOCNETV_CLI"
else
  CLI="$(find_socnetv_cli "$ROOT_DIR" "$BUILD_TYPE" 2>/dev/null || true)"
fi

if [[ -z "${CLI:-}" || ! -x "$CLI" ]]; then
  echo "[ERROR] socnetv-cli not found/executable." >&2
  echo "Hint: SOCNETV_CLI=/full/path/to/socnetv-cli $0" >&2
  exit 2
fi

echo "[golden] Using CLI: $CLI"

BASE_DISTANCE="${ROOT_DIR}/src/tools/baselines/distance"
BASE_REACH="${ROOT_DIR}/src/tools/baselines/reachability"
BASE_WALKS="${ROOT_DIR}/src/tools/baselines/walks"
BASE_PROM="${ROOT_DIR}/src/tools/baselines/prominence"
BASE_IO="${ROOT_DIR}/src/tools/baselines/io_roundtrip"
BASE_CLUST="${ROOT_DIR}/src/tools/baselines/clustering"
BASE_CONN="${ROOT_DIR}/src/tools/baselines/connectivity"
BASE_MATRIX="${ROOT_DIR}/src/tools/baselines/matrix"
BASE_VCONN="${ROOT_DIR}/src/tools/baselines/vertex_connectivity"
BASE_SIGNED="${ROOT_DIR}/src/tools/baselines/signed"
BASE_GDELT="${ROOT_DIR}/src/tools/baselines/gdelt"
BASE_COMM="${ROOT_DIR}/src/tools/baselines/community"
DATA="${ROOT_DIR}/src/data"

# --update dumps fresh JSON whose dataset.path field records whatever -i path was passed in
# (informational only, never compared) - use a relative form there so it matches the existing
# baseline corpus's convention instead of embedding this machine's absolute path.
if (( UPDATE )); then
  DATA="src/data"
fi

if [[ ! -x "$CLI" ]]; then
  echo "[ERROR] socnetv-cli not found/executable at: $CLI"
  echo "Build it first (e.g. cmake --build build -j)."
  exit 2
fi

FAILS=0

# Every run_case_* function below shares the same shape: with --update it dumps fresh JSON
# over the baseline; otherwise it compares against the baseline as usual. The mode switch
# lives in this one place so a `run_case_*` call site never needs to know about --update.
run_case() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")   # all but last arg
  local baseline="${!#}"       # last arg

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_reachability() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel reachability -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel reachability -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_walks() {
  local input="$1"
  local ftype="$2"
  local walks_len="$3"
  local flags=("${@:4:${#}-4}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel walks_matrix --walks-length "$walks_len" -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel walks_matrix --walks-length "$walks_len" -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_prominence() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel prominence -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel prominence -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_clustering() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel clustering -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel clustering -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_connectivity() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel connectivity -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel connectivity -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_matrix() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel matrix -i "$input" -f "$ftype" -c 0 "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel matrix -i "$input" -f "$ftype" -c 0 "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_vertex_connectivity() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel vertex_connectivity -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel vertex_connectivity -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_community() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel community -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel community -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_signed() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel signed -i "$input" -f "$ftype" "${flags[@]}" --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel signed -i "$input" -f "$ftype" "${flags[@]}" --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_gdelt() {
  local input="$1"
  local ftype="$2"
  local flags=("${@:3:${#}-3}")
  local baseline="${!#}"

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel gdelt -i "$input" -f "$ftype" ${flags[@]+"${flags[@]}"} --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel gdelt -i "$input" -f "$ftype" ${flags[@]+"${flags[@]}"} --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

run_case_io() {
  local input="$1"
  local ftype="$2"
  shift 2

  local baseline="${!#}"
  local flags=()
  if (( $# > 1 )); then
    flags=("${@:1:$#-1}")
  fi

  echo "==> $(basename "$baseline")"
  if (( UPDATE )); then
    "$CLI" --kernel io_roundtrip -i "$input" -f "$ftype" \
         ${flags[@]+"${flags[@]}"} --dump-json "$baseline"
    return
  fi
  if ! "$CLI" --kernel io_roundtrip -i "$input" -f "$ftype" \
       ${flags[@]+"${flags[@]}"} --compare-json "$baseline"; then
    echo "[FAIL] $(basename "$baseline")"
    FAILS=$((FAILS+1))
  fi
}

# A file the parsers must refuse: the load fails (exit status 1) and its message holds the given text.
# Usage: run_case_load_error <file> <ftype> <text the message must hold> [kernel flags...]
run_case_load_error() {
  local input="$1"
  local ftype="$2"
  local expect="$3"
  shift 3

  echo "==> load error: $(basename "$input")"
  if (( UPDATE )); then
    return
  fi
  local out status
  out=$("$CLI" --kernel io_roundtrip -i "$input" -f "$ftype" "$@" 2>&1)
  status=$?
  if (( status == 0 )) || [[ "$out" != *"$expect"* ]]; then
    echo "[FAIL] $(basename "$input"): expected a failed load whose message holds '$expect'"
    echo "$out" | grep LOAD_MSG
    FAILS=$((FAILS+1))
  fi
}

# --- Cases (extend this list as kernels grow) ---

# DISTANCE (schema v1)
run_case \
  "${DATA}/Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj" \
  2 \
  -c 1 -w 0 -x 1 -k 0 \
  "${BASE_DISTANCE}/DunbarGelada_H22a__FT2__C1_W0_IW1_DI0.json"

run_case \
  "${DATA}/Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj" \
  2 \
  -c 1 -w 1 -x 1 -k 0 \
  "${BASE_DISTANCE}/DunbarGelada_H22a__FT2__C1_W1_IW1_DI0.json"

run_case \
  "${DATA}/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl" \
  5 \
  -c 1 -w 0 -x 1 -k 0 \
  "${BASE_DISTANCE}/StokmanZiegler_Netherlands__FT5__C1_W0_IW1_DI0.json"

run_case \
  "${DATA}/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl" \
  5 \
  -c 1 -w 1 -x 1 -k 0 \
  "${BASE_DISTANCE}/StokmanZiegler_Netherlands__FT5__C1_W1_IW1_DI0.json"

# WeightedTies_Dir_N5_SigmaRegression (#283's fixture) had no distance-kernel coverage until now -
# only prominence/signed used it, neither of which reports diameter/avg_distance. That gap let
# #286 (diameter tracked from relaxation events instead of final per-vertex distances) ship
# undetected. diameter=22, avg_distance=8.8 independently verified before this baseline was
# committed - see #286.
run_case \
  "${DATA}/WeightedTies_Dir_N5_SigmaRegression.paj" \
  2 \
  -c 1 -w 1 -x 0 -k 0 \
  "${BASE_DISTANCE}/WeightedTies_Dir_N5_SigmaRegression__FT2__C1_W1_IW0_DI0.json"

# Isolates/disconnection coverage: undirected, weighted, two components + one true isolate
# (vertex F, degree 0). Independently hand-verified (avg_distance, diameter, disconnected_pairs,
# per-node distance_sum/BC/SC/eccentricity_inf all derived by hand from the topology).
run_case \
  "${DATA}/TinyDisconnectedWeighted_Undir_N6_E4.paj" \
  2 \
  -c 1 -w 1 -x 0 -k 0 \
  "${BASE_DISTANCE}/TinyDisconnectedWeighted_Undir_N6_E4__FT2__C1_W1_IW0_DI0.json"

# Same isolates/disconnection coverage, directed: two components, no isolate (every vertex has
# degree >= 1) but two dead-end sinks (C, E) with distance_sum=0. Independently hand-verified.
run_case \
  "${DATA}/TinyDisconnectedWeighted_Dir_N5_E3.paj" \
  2 \
  -c 1 -w 1 -x 0 -k 0 \
  "${BASE_DISTANCE}/TinyDisconnectedWeighted_Dir_N5_E3__FT2__C1_W1_IW0_DI0.json"

# REACHABILITY (schema v2)
run_case_reachability \
  "${DATA}/Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj" \
  2 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_REACH}/DunbarGelada_H22a__REACH__V2.json"

run_case_reachability \
  "${DATA}/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl" \
  5 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_REACH}/StokmanZiegler_Netherlands__REACH__V2.json"

# Isolates/disconnection coverage (topology-only kernel, no weighted axis - see coverage matrix
# in the WS6.8 roadmap doc). Independently hand-verified: reachable_pairs/density and the full
# block-structured matrix derived from the topology by hand.
run_case_reachability \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_REACH}/TinyDisconnected_Undir_N6_E4__REACH__V2.json"

run_case_reachability \
  "${DATA}/TinyDisconnected_Dir_N5_E3.paj" \
  2 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_REACH}/TinyDisconnected_Dir_N5_E3__REACH__V2.json"

# WALKS MATRIX (schema v3)
run_case_walks \
  "${DATA}/Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj" \
  2 \
  6 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_WALKS}/DunbarGelada_H22a__WALKS_K6__V3.json"

run_case_walks \
  "${DATA}/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl" \
  5 \
  6 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_WALKS}/StokmanZiegler_Netherlands__WALKS_K6__V3.json"

run_case_walks \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  2 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_WALKS}/TinyPath_N3_E2__WALKS_K2__V3.json"

# Isolates/disconnection coverage. Independently hand-verified: the K=2 walk matrix has zero
# cross-component cells by construction (no walk of any length can cross a disconnected boundary),
# and every within-component cell derived by hand from the topology.
run_case_walks \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  2 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_WALKS}/TinyDisconnected_Undir_N6_E4__WALKS_K2__V3.json"

run_case_walks \
  "${DATA}/TinyDisconnected_Dir_N5_E3.paj" \
  2 \
  2 \
  -w 1 -x 1 -k 0 -c 0 \
  "${BASE_WALKS}/TinyDisconnected_Dir_N5_E3__WALKS_K2__V3.json"

# PROMINENCE (schema v4)
run_case_prominence \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_PROM}/TinyPath_N3_E2__PROM__V4__FT2__W0_IW1_DI0.json"

run_case_prominence \
  "${DATA}/TinyDirChain_N3.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_PROM}/TinyDirChain_N3__PROM__V4__FT2__W0_IW1_DI0.json"

run_case_prominence \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_PROM}/Krackhardt_Kite_N10__PROM__V4__FT2__W0_IW1_DI0.json"

run_case_prominence \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 1 -x 1 -k 0 \
  "${BASE_PROM}/Krackhardt_Kite_N10__PROM__V4__FT2__W1_IW1_DI0.json"

# Small directed, weighted, ties-heavy fixture: a vertex is relaxed to a strictly shorter
# distance more than once within a single source's Dijkstra pass, and predecessors that were
# only tentatively best now need replacing rather than accumulating - the specific shape
# regular random/complete-graph fixtures don't reliably exercise. Same network in three formats
# (Pajek, GraphML, UCINET DL) so the fix is protected regardless of which parser path is used.
run_case_prominence \
  "${DATA}/WeightedTies_Dir_N5_SigmaRegression.paj" \
  2 \
  -c 1 -w 1 -x 0 -k 0 \
  "${BASE_PROM}/WeightedTies_Dir_N5_SigmaRegression__PROM__V4__FT2__W1_IW0_DI0.json"

run_case_prominence \
  "${DATA}/WeightedTies_Dir_N5_SigmaRegression.graphml" \
  1 \
  -c 1 -w 1 -x 0 -k 0 \
  "${BASE_PROM}/WeightedTies_Dir_N5_SigmaRegression__PROM__V4__FT1__W1_IW0_DI0.json"

run_case_prominence \
  "${DATA}/WeightedTies_Dir_N5_SigmaRegression.dl" \
  5 \
  -c 1 -w 1 -x 0 -k 0 \
  "${BASE_PROM}/WeightedTies_Dir_N5_SigmaRegression__PROM__V4__FT5__W1_IW0_DI0.json"

run_case_prominence \
  "${DATA}/Sampson_Monks_N18.net" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_PROM}/Sampson_Monks_N18__PROM__V4__FT2__W0_IW1_DI0.json"

# Weighted + isolate coverage (previously missing - see kernel_prominence_v4.cpp's
# centralityInformation()/centralityEigenvector() arg-shift fix, which this combination
# would have caught: considerWeights=1 with an isolate present, varying inverseWeights and
# dropIsolates independently).
run_case_prominence \
  "${DATA}/TinyWeightedIsolate_Undir_N4_E2.paj" \
  2 \
  -w 1 -x 1 -k 0 \
  "${BASE_PROM}/TinyWeightedIsolate_Undir_N4_E2__PROM__V4__FT2__W1_IW1_DI0.json"

run_case_prominence \
  "${DATA}/TinyWeightedIsolate_Undir_N4_E2.paj" \
  2 \
  -w 1 -x 1 -k 1 \
  "${BASE_PROM}/TinyWeightedIsolate_Undir_N4_E2__PROM__V4__FT2__W1_IW1_DI1.json"

run_case_prominence \
  "${DATA}/TinyWeightedIsolate_Undir_N4_E2.paj" \
  2 \
  -w 1 -x 0 -k 0 \
  "${BASE_PROM}/TinyWeightedIsolate_Undir_N4_E2__PROM__V4__FT2__W1_IW0_DI0.json"

# Katz/Bonacich on binary vs. real (non-unit) weights, both raw and inverted (WS11, #10/#39) -
# closes a verification gap: every other Katz/Bonacich baseline above only ever exercised binary
# adjacency (considerWeights=0), never real edge weights or the inverseWeights transformation.
# All three computed independently via Gauss-Jordan elimination in plain Python against the same
# A-B(2.5)-C(1.5) weighted path (isolate D dropped) before being dumped.
run_case_prominence \
  "${DATA}/TinyWeightedIsolate_Undir_N4_E2.paj" \
  2 \
  -w 0 -x 1 -k 1 --katz-alpha 0.2 --bonacich-alpha 1 --bonacich-beta 0.3 \
  "${BASE_PROM}/TinyWeightedIsolate_Undir_N4_E2__PROM__V4__FT2__W0_IW1_DI1_KA0.2_BA1_BB0.3.json"

run_case_prominence \
  "${DATA}/TinyWeightedIsolate_Undir_N4_E2.paj" \
  2 \
  -w 1 -x 0 -k 1 --katz-alpha 0.171499 --bonacich-alpha 1 --bonacich-beta 0.171499 \
  "${BASE_PROM}/TinyWeightedIsolate_Undir_N4_E2__PROM__V4__FT2__W1_IW0_DI1_KA0.171499_BA1_BB0.171499.json"

run_case_prominence \
  "${DATA}/TinyWeightedIsolate_Undir_N4_E2.paj" \
  2 \
  -w 1 -x 1 -k 1 --katz-alpha 0.2 --bonacich-alpha 1 --bonacich-beta 0.3 \
  "${BASE_PROM}/TinyWeightedIsolate_Undir_N4_E2__PROM__V4__FT2__W1_IW1_DI1_KA0.2_BA1_BB0.3.json"

# Isolates/disconnection coverage: a genuine multi-component disconnected graph (not just a
# single isolate, unlike TinyWeightedIsolate_Undir_N4_E2 above). Reuses the distance kernel's
# already-verified fixtures. Independently verified: DC/DP (out/in-degree) and BC/SC match this
# fixture's already-verified distance-kernel baseline; IC=0 for every node confirmed correct via
# a hand-computed determinant of the symmetrized weight matrix (genuinely singular on a
# disconnected graph, not a silent failure); PRP(isolate)=1/N and PP(isolate)=0 match their
# documented isolate-handling behavior.
run_case_prominence \
  "${DATA}/TinyDisconnectedWeighted_Undir_N6_E4.paj" \
  2 \
  -w 1 -x 0 -k 0 \
  "${BASE_PROM}/TinyDisconnectedWeighted_Undir_N6_E4__PROM__V4__FT2__W1_IW0_DI0.json"

run_case_prominence \
  "${DATA}/TinyDisconnectedWeighted_Dir_N5_E3.paj" \
  2 \
  -w 1 -x 0 -k 0 \
  "${BASE_PROM}/TinyDisconnectedWeighted_Dir_N5_E3__PROM__V4__FT2__W1_IW0_DI0.json"

# Katz Centrality (WS11, #10) - each value independently cross-checked against a hand-derived
# reference computation (Gauss-Jordan elimination of (I - alpha*A^T) in plain Python) before
# being dumped, not just accepted as "whatever the code produced."
run_case_prominence \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  -w 0 -x 1 -k 0 --katz-alpha 0.2 \
  "${BASE_PROM}/TinyPath_N3_E2__PROM__V4__FT2__W0_IW1_DI0_KA0.2.json"

run_case_prominence \
  "${DATA}/TinyDirChain_N3.paj" \
  2 \
  -w 0 -x 1 -k 0 --katz-alpha 0.5 \
  "${BASE_PROM}/TinyDirChain_N3__PROM__V4__FT2__W0_IW1_DI0_KA0.5.json"

# alpha=0.8 exceeds this graph's 1/lambda_max (~0.707) - locks in the boundary-rejection path
# (all-zero KC/SKC), not just the happy path.
run_case_prominence \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  -w 0 -x 1 -k 0 --katz-alpha 0.8 \
  "${BASE_PROM}/TinyPath_N3_E2__PROM__V4__FT2__W0_IW1_DI0_KA0.8_reject.json"

run_case_prominence \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 0 -x 1 -k 0 --katz-alpha 0.1 \
  "${BASE_PROM}/Krackhardt_Kite_N10__PROM__V4__FT2__W0_IW1_DI0_KA0.1.json"

# Bonacich Power Centrality (WS11, #39) - each value independently cross-checked against a
# hand-derived reference computation (Gauss-Jordan elimination of (I - beta*A^T) in plain Python)
# before being dumped, same discipline as Katz above.
run_case_prominence \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  -w 0 -x 1 -k 0 --bonacich-alpha 1 --bonacich-beta 0.5 \
  "${BASE_PROM}/TinyPath_N3_E2__PROM__V4__FT2__W0_IW1_DI0_BA1_BB0.5.json"

run_case_prominence \
  "${DATA}/TinyDirChain_N3.paj" \
  2 \
  -w 0 -x 1 -k 0 --bonacich-alpha 1 --bonacich-beta -0.5 \
  "${BASE_PROM}/TinyDirChain_N3__PROM__V4__FT2__W0_IW1_DI0_BA1_BB-0.5.json"

# beta=0.75 exceeds this graph's 1/lambda_max (~0.707) - locks in the boundary-rejection path
# (all-zero BPC/SBPC), not just the happy path.
run_case_prominence \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  -w 0 -x 1 -k 0 --bonacich-alpha 1 --bonacich-beta 0.75 \
  "${BASE_PROM}/TinyPath_N3_E2__PROM__V4__FT2__W0_IW1_DI0_BA1_BB0.75_reject.json"

# beta=-0.6 (negative, within bound) deliberately exercises Bonacich's signature sign-flip
# behavior: node 2 (tied to both endpoints) gains a large positive score while both endpoints
# come out NEGATIVE - hand-verified via the same Gauss-Jordan cross-check.
run_case_prominence \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  -w 0 -x 1 -k 0 --bonacich-alpha 1 --bonacich-beta -0.6 \
  "${BASE_PROM}/TinyPath_N3_E2__PROM__V4__FT2__W0_IW1_DI0_BA1_BB-0.6_negflip.json"

run_case_prominence \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 0 -x 1 -k 0 --bonacich-alpha 1 --bonacich-beta 0.1 \
  "${BASE_PROM}/Krackhardt_Kite_N10__PROM__V4__FT2__W0_IW1_DI0_BA1_BB0.1.json"

# Directed acyclic (nilpotent) + weighted, alpha/beta=1 (WS11, #10/#39) - locks in the
# Matrix::powerIteration() fix for lambdaMax on nilpotent matrices (any directed graph with no
# cycles - a DAG/tree/chain): the true lambda_max is exactly 0 there (no convergence bound, any
# value works), but a pre-existing divide-by-zero safety substitution was incorrectly reported
# as lambdaMax=1 instead, causing Katz/Bonacich to wrongly reject alpha/beta >= 1 on such graphs.
# alpha=beta=1 here would have been (incorrectly) rejected before the fix. Both raw and inverted
# weights independently verified via Gauss-Jordan elimination in plain Python.
run_case_prominence \
  "${DATA}/TinyDirWeighted_N3.paj" \
  2 \
  -w 1 -x 0 -k 0 --katz-alpha 1 --bonacich-alpha 1 --bonacich-beta 1 \
  "${BASE_PROM}/TinyDirWeighted_N3__PROM__V4__FT2__W1_IW0_DI0_KA1_BA1_BB1.json"

run_case_prominence \
  "${DATA}/TinyDirWeighted_N3.paj" \
  2 \
  -w 1 -x 1 -k 0 --katz-alpha 1 --bonacich-alpha 1 --bonacich-beta 1 \
  "${BASE_PROM}/TinyDirWeighted_N3__PROM__V4__FT2__W1_IW1_DI0_KA1_BA1_BB1.json"

# Signed_Dir_N4_NoCycle: the prominence kernel's only fixture with a negative edge weight, so
# signedDegreePos/Neg/Ratio/Net (WS18 P3) actually get exercised with a real negative split
# instead of every other fixture's degenerate all-positive case (pos==DC, neg==0 everywhere).
# See WS18 P3 (docs/roadmaps/roadmap_ws18_signed_network_analysis.md).
run_case_prominence \
  "${DATA}/Signed_Dir_N4_NoCycle.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_PROM}/Signed_Dir_N4_NoCycle__PROM__V4__FT2__W1_IW0_DI0.json"

# PN Centrality (WS18 P3, #301) - out/in modes need a directed signed fixture (reusing
# Signed_Dir_N4_NoCycle), all mode needs an undirected one (new Signed_Undir_N4, same edge
# weights/signs, just undirected - no other undirected signed fixture exists yet). All three
# independently verified against a from-scratch Python solve, not just self-consistency.
run_case_prominence \
  "${DATA}/Signed_Dir_N4_NoCycle.paj" \
  2 \
  -w 1 -x 0 --pn-mode out \
  "${BASE_PROM}/Signed_Dir_N4_NoCycle__PROM__V4__FT2__W1_IW0_DI0__pn_out.json"

run_case_prominence \
  "${DATA}/Signed_Dir_N4_NoCycle.paj" \
  2 \
  -w 1 -x 0 --pn-mode in \
  "${BASE_PROM}/Signed_Dir_N4_NoCycle__PROM__V4__FT2__W1_IW0_DI0__pn_in.json"

run_case_prominence \
  "${DATA}/Signed_Undir_N4.paj" \
  2 \
  -w 1 -x 0 --pn-mode all \
  "${BASE_PROM}/Signed_Undir_N4__PROM__V4__FT2__W1_IW0_DI0__pn_all.json"

# IO ROUNDTRIP (schema v5)
run_case_io "${DATA}/TinyAdj_Undir_N3.adj" 3 -d " " -l 0 "${BASE_IO}/TinyAdj_Undir_N3__FT3.json"
run_case_io "${DATA}/TinyAdj_Weighted_Dir_N3.adj" 3 -d " " -l 0 "${BASE_IO}/TinyAdj_Weighted_Dir_N3__FT3.json"
run_case_io "${DATA}/TinyGraphML_Weighted_Dir_N3.graphml" 1 "${BASE_IO}/TinyGraphML_Weighted_Dir_N3__FT1.json"
run_case_io "${DATA}/Padgett_Florentine_Families.paj" 2 "${BASE_IO}/Padgett_Florentine_Families__FT2_multirel.json"
run_case_io "${DATA}/Benchmark_BA_Directed_N500_m3.paj" 2 "${BASE_IO}/Benchmark_BA_Directed_N500_m3__FT2_big.json"

# Tab-delimited adjacency matrix and edge list (#315). The matrix is the weighted directed one of the
# space-delimited case above; the edge list has labels with spaces, which only a tab can separate.
TAB=$'\t'
run_case_io "${DATA}/TinyAdj_Weighted_Dir_N3_Tab.adj" 3 -d "$TAB" -l 0 "${BASE_IO}/TinyAdj_Weighted_Dir_N3_Tab__FT3.json"
run_case_prominence \
  "${DATA}/TinyEdgeList_Weighted_Dir_N3_Tab.wlst" \
  7 \
  -d "$TAB" -w 1 -x 1 -k 0 \
  "${BASE_PROM}/TinyEdgeList_Weighted_Dir_N3_Tab__PROM__V4__FT7__W1_IW1_DI0.json"

# Rows the parsers refuse, with the cause named in the message (#302, #315)
BASE_IO_ERRORS="${ROOT_DIR}/src/tools/baselines/io_errors"
run_case_load_error "${BASE_IO_ERRORS}/Adj_TrailingComma_OneRow.adj" 3 "adds an empty field" -d "," -l 0
run_case_load_error "${BASE_IO_ERRORS}/Adj_EmptyCell_Tab.adj" 3 "Element (2, 2) is empty" -d "$TAB" -l 0
run_case_load_error "${BASE_IO_ERRORS}/EdgeList_EmptyTarget_Tab.wlst" 7 "has an empty field (field 2)" -d "$TAB"
run_case_load_error "${BASE_IO_ERRORS}/EdgeList_TrailingTab_Simple.lst" 8 "adds an empty field" -d "$TAB"

# GraphViz and GML round trips; GML labels with spaces, entities and a non-ASCII letter, and an edge label
run_case_io "${DATA}/TinyGraphviz_Dir_N3.dot" 4 "${BASE_IO}/TinyGraphviz_Dir_N3__FT4.json"
run_case_io "${DATA}/TinyGML_Weighted_Dir_N3.gml" 6 "${BASE_IO}/TinyGML_Weighted_Dir_N3__FT6_weighted.json"
run_case_io "${DATA}/GML_Special_Labels.gml" 6 "${BASE_IO}/GML_Special_Labels__FT6.json"
# GML as graph editors and network data sets write it (#8): graphics, nested lists, other attributes
run_case_io "${DATA}/GML_Graphics_Attributes.gml" 6 "${BASE_IO}/GML_Graphics_Attributes__FT6.json"
run_case_io "${DATA}/GML_Newman_Style.gml" 6 "${BASE_IO}/GML_Newman_Style__FT6.json"
# Famous data sets in GML (the larger ones are checked for their node and tie counts by --check-formats)
for gml_set in Knuth_Les_Miserables_Coappearances Lusseau_Dolphins_Doubtful_Sound Krebs_Political_Books_Copurchasing \
               Girvan_Newman_American_College_Football Newman_Adjectives_Nouns_David_Copperfield; do
  run_case_io "${DATA}/${gml_set}.gml" 6 "${BASE_IO}/${gml_set}__FT6.json"
done

# Directed signed networks (WS18, #303): negative ties and ties in both directions must survive a write and a read
run_case_io "${DATA}/Signed_Dir_N6_Semicycle_Unbalanced.paj" 2 "${BASE_IO}/Signed_Dir_N6_Semicycle_Unbalanced__FT2.json"
run_case_io "${DATA}/Signed_Dir_N6_Semicycle_Unbalanced.graphml" 1 "${BASE_IO}/Signed_Dir_N6_Semicycle_Unbalanced__FT1.json"
run_case_io "${DATA}/Signed_Dir_N6_Semicycle_Unbalanced.gml" 6 "${BASE_IO}/Signed_Dir_N6_Semicycle_Unbalanced__FT6.json"
run_case_io "${DATA}/Signed_Undir_N8_Frustration.paj" 2 "${BASE_IO}/Signed_Undir_N8_Frustration__FT2.json"
run_case_io "${DATA}/TinyEdgeList_Weighted_Dir_N3.wlst" 7 "${BASE_IO}/TinyEdgeList_Weighted_Dir_N3__FT7.json"
run_case_io "${DATA}/TinyGraphviz_Undir_N3.dot" 4 "${BASE_IO}/TinyGraphviz_Undir_N3__FT4.json"

# UCINET FT5 (export not supported — load + signature baseline only)
run_case_io "${DATA}/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl" 5 "${BASE_IO}/StokmanZiegler_Netherlands__FT5__IO__V5.json"
run_case_io "${DATA}/Bernard_Killworth_Fraternity.dl" 5 "${BASE_IO}/Bernard_Killworth_Fraternity__FT5__IO__V5.json"


# CLUSTERING (schema v6)
run_case_clustering \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/Krackhardt_Kite_N10__CLUST__V6__FT2__W0_IW1_DI0.json"

run_case_clustering \
  "${DATA}/TinyDirChain_N3.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/TinyDirChain_N3__CLUST__V6__FT2__W0_IW1_DI0.json"

# Isolates/disconnection coverage. Independently verified: cliques/CLC/triad_census all
# cross-checked against a standalone networkx script (not SocNetV's own code).
run_case_clustering \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/TinyDisconnected_Undir_N6_E4__CLUST__V6__FT2__W0_IW1_DI0.json"

# Fix #296: dedicated UPGMA coverage. Earlier merges here involve equal-sized clusters,
# where UPGMA and the default WPGMA formula agree - see the baseline above for the
# identical-up-to-that-point WPGMA result on the same fixture. The final merge level does
# differ (unweighted vs size-weighted averaging over the accumulated cluster distances).
# Independently verified via a standalone size-weighted-average-linkage reimplementation.
run_case_clustering \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-method upgma \
  "${BASE_CLUST}/TinyDisconnected_Undir_N6_E4__CLUST__V6__FT2__W0_IW1_DI0__upgma.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_Dir_N5_E3.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/TinyDisconnected_Dir_N5_E3__CLUST__V6__FT2__W0_IW1_DI0.json"

# #297: geodesic-distances input with unreachable pairs. Each strongly connected group is
# clustered on its own, so the dump has one tree per group plus a "groups" list. Independently
# verified: for 40 combinations (2 fixtures x single/complete/WPGMA/UPGMA x 5 measures) the
# strongly connected groups, the dissimilarities and the per-group merge levels and members
# were recomputed outside SocNetV and agree. TinyDisconnected_DirScc_N8_E9 has two
# strongly connected groups joined by a one-way arc, plus an isolate. The last case drops an
# isolate that sits between other actors (-k 1), so rows and vertex numbers differ.
run_case_clustering \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method single --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyDisconnected_Undir_N6_E4__CLUST__V6__FT2__W0_IW1_DI0__dist_single_euclidean.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method complete --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyDisconnected_Undir_N6_E4__CLUST__V6__FT2__W0_IW1_DI0__dist_complete_euclidean.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method average --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyDisconnected_Undir_N6_E4__CLUST__V6__FT2__W0_IW1_DI0__dist_average_euclidean.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method upgma --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyDisconnected_Undir_N6_E4__CLUST__V6__FT2__W0_IW1_DI0__dist_upgma_euclidean.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method upgma --dissimilarity-measure jaccard \
  "${BASE_CLUST}/TinyDisconnected_Undir_N6_E4__CLUST__V6__FT2__W0_IW1_DI0__dist_upgma_jaccard.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_DirScc_N8_E9.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method single --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyDisconnected_DirScc_N8_E9__CLUST__V6__FT2__W0_IW1_DI0__dist_single_euclidean.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_DirScc_N8_E9.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method complete --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyDisconnected_DirScc_N8_E9__CLUST__V6__FT2__W0_IW1_DI0__dist_complete_euclidean.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_DirScc_N8_E9.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method average --dissimilarity-measure manhattan \
  "${BASE_CLUST}/TinyDisconnected_DirScc_N8_E9__CLUST__V6__FT2__W0_IW1_DI0__dist_average_manhattan.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_DirScc_N8_E9.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method upgma --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyDisconnected_DirScc_N8_E9__CLUST__V6__FT2__W0_IW1_DI0__dist_upgma_euclidean.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_DirScc_N8_E9.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method upgma --dissimilarity-measure chebyshev \
  "${BASE_CLUST}/TinyDisconnected_DirScc_N8_E9__CLUST__V6__FT2__W0_IW1_DI0__dist_upgma_chebyshev.json"

run_case_clustering \
  "${DATA}/TinyDisconnected_DirScc_N8_E9.paj" \
  2 \
  -w 0 -x 1 -k 0 --clustering-input distances --clustering-method complete --dissimilarity-measure hamming \
  "${BASE_CLUST}/TinyDisconnected_DirScc_N8_E9__CLUST__V6__FT2__W0_IW1_DI0__dist_complete_hamming.json"

run_case_clustering \
  "${DATA}/TinyIsolateMiddle_Undir_N4_E2.paj" \
  2 \
  -w 0 -x 1 -k 1 --clustering-input distances --clustering-method single --dissimilarity-measure euclidean \
  "${BASE_CLUST}/TinyIsolateMiddle_Undir_N4_E2__CLUST__V6__FT2__W0_IW1_DI1__dist_single_euclidean.json"

run_case_clustering \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/TinyPath_N3_E2__CLUST__V6__FT2__W0_IW1_DI0.json"

run_case_clustering \
  "${DATA}/Sampson_Monks_N18.net" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/Sampson_Monks_N18__CLUST__V6__FT2__W0_IW1_DI0.json"

run_case_clustering \
  "${DATA}/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl" \
  5 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/StokmanZiegler_Netherlands__CLUST__V6__FT5__W0_IW1_DI0.json"

run_case_clustering \
  "${DATA}/Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl" \
  5 \
  -w 1 -x 1 -k 0 \
  "${BASE_CLUST}/StokmanZiegler_Netherlands__CLUST__V6__FT5__W1_IW1_DI0.json"

run_case_clustering \
  "${DATA}/Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj" \
  2 \
  -w 0 -x 1 -k 0 \
  "${BASE_CLUST}/DunbarGelada_H22a__CLUST__V6__FT2__W0_IW1_DI0.json"

run_case_clustering \
  "${DATA}/Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj" \
  2 \
  -w 1 -x 1 -k 0 \
  "${BASE_CLUST}/DunbarGelada_H22a__CLUST__V6__FT2__W1_IW1_DI0.json"

# CONNECTIVITY (schema v7)
run_case_connectivity \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  "${BASE_CONN}/TinyDisconnected_Undir_N6_E4__CONN__V7__FT2.json"

run_case_connectivity \
  "${DATA}/TinyDisconnected_Dir_N5_E3.paj" \
  2 \
  "${BASE_CONN}/TinyDisconnected_Dir_N5_E3__CONN__V7__FT2.json"

run_case_connectivity \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  "${BASE_CONN}/TinyPath_N3_E2__CONN__V7__FT2.json"

run_case_connectivity \
  "${DATA}/TinyIsolated_Dir_N2_E0.paj" \
  2 \
  "${BASE_CONN}/TinyIsolated_Dir_N2_E0__CONN__V7__FT2.json"

run_case_connectivity \
  "${DATA}/TinyArc_Dir_N2_E1.paj" \
  2 \
  "${BASE_CONN}/TinyArc_Dir_N2_E1__CONN__V7__FT2.json"

run_case_connectivity \
  "${DATA}/TinyWeaklyConn_Dir_N3_E2.paj" \
  2 \
  "${BASE_CONN}/TinyWeaklyConn_Dir_N3_E2__CONN__V7__FT2.json"

run_case_connectivity \
  "${DATA}/TinyIsolated_Undir_N3_E0.paj" \
  2 \
  "${BASE_CONN}/TinyIsolated_Undir_N3_E0__CONN__V7__FT2.json"

# Strong connectivity (--connectivity-type strong) - only meaningfully distinct from weak on
# directed graphs, so only the datasets above that actually parse as directed get a strong-mode
# baseline too (TinyIsolated_Dir_N2_E0 has zero edges and parses as undirected, so it's skipped).
run_case_connectivity \
  "${DATA}/TinyDisconnected_Dir_N5_E3.paj" \
  2 \
  --connectivity-type strong \
  "${BASE_CONN}/TinyDisconnected_Dir_N5_E3__CONN__V7__FT2__STRONG.json"

run_case_connectivity \
  "${DATA}/TinyArc_Dir_N2_E1.paj" \
  2 \
  --connectivity-type strong \
  "${BASE_CONN}/TinyArc_Dir_N2_E1__CONN__V7__FT2__STRONG.json"

run_case_connectivity \
  "${DATA}/TinyWeaklyConn_Dir_N3_E2.paj" \
  2 \
  --connectivity-type strong \
  "${BASE_CONN}/TinyWeaklyConn_Dir_N3_E2__CONN__V7__FT2__STRONG.json"

# MATRIX (schema v8) - see WS6.7 in roadmap_ws6_testing_ci_regression.md.
# Note: Benchmark_BA_Directed_N500_m3 is dumped in summary mode (row/col sums, trace,
# sampled cells) and skips the total_walks category - see kTotalWalksSkipThreshold in
# kernel_matrix_v8.cpp for why (total walks alone measured ~9 min at N=500).
run_case_matrix \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  "${BASE_MATRIX}/TinyPath_N3_E2__MATRIX__V8__FT2__W0_IW1_DI0.json"

run_case_matrix \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  "${BASE_MATRIX}/TinyDisconnected_Undir_N6_E4__MATRIX__V8__FT2__W0_IW1_DI0.json"

run_case_matrix \
  "${DATA}/Benchmark_BA_Directed_N500_m3.paj" \
  2 \
  "${BASE_MATRIX}/Benchmark_BA_Directed_N500_m3__MATRIX__V8__FT2__W0_IW1_DI0.json"

# WS6.8: first weighted matrix baseline (adjacency/distances/similarity/etc. all read real
# weight values when considerWeights=true, unlike connectivity/vertex_connectivity/
# reachability/walks, which are edge-existence-only - see the coverage matrix in
# roadmap_ws6_testing_ci_regression.md). Also exercises the reciprocal-ties-only rule for
# clique co-membership: A->B, B->C are one-directional, so no pair is mutually tied and the
# expected clique_comembership is the identity matrix (each vertex its own singleton clique).
run_case_matrix \
  "${DATA}/TinyDirWeighted_N3.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_MATRIX}/TinyDirWeighted_N3__MATRIX__V8__FT2__W1_IW0_DI0.json"

# Signed_Dir_N4_NoCycle: the matrix kernel's only fixture with a negative edge weight, so
# matrices.spectral_radius.has_negative_entry actually exercises true (every other matrix
# baseline above is non-negative, so that branch would otherwise never be regression-tested) -
# and matrices.spectral_radius.exact is correctly omitted rather than computed on a matrix
# Perron-Frobenius doesn't apply to. See WS18 P3 (docs/roadmaps/roadmap_ws18_signed_network_analysis.md).
run_case_matrix \
  "${DATA}/Signed_Dir_N4_NoCycle.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_MATRIX}/Signed_Dir_N4_NoCycle__MATRIX__V8__FT2__W1_IW0_DI0.json"

# Fix #279: TinyArc_Dir_N2_E1 (N=2, one directed arc) is the minimal fixture that drives
# similarityMatrix()/pearsonCorrelationCoefficients() into their degenerate empty-sample
# case (ties==0 for Jaccard/Simple-Matching, N-2<=0 for Pearson) under the default
# diagonal=false - before the fix this produced NaN entries; these three baselines pin the
# post-fix fallback value (0) for each measure.
run_case_matrix \
  "${DATA}/TinyArc_Dir_N2_E1.paj" \
  2 \
  --similarity-measure simple_matching \
  "${BASE_MATRIX}/TinyArc_Dir_N2_E1__MATRIX__V8__FT2__W0_IW1_DI0__simple_matching.json"

run_case_matrix \
  "${DATA}/TinyArc_Dir_N2_E1.paj" \
  2 \
  --similarity-measure jaccard \
  "${BASE_MATRIX}/TinyArc_Dir_N2_E1__MATRIX__V8__FT2__W0_IW1_DI0__jaccard.json"

run_case_matrix \
  "${DATA}/TinyArc_Dir_N2_E1.paj" \
  2 \
  --similarity-measure pearson \
  "${BASE_MATRIX}/TinyArc_Dir_N2_E1__MATRIX__V8__FT2__W0_IW1_DI0__pearson.json"

# similarityMatrix()'s Jaccard branch didn't exclude RAND_MAX (the "unreachable" sentinel)
# from its match/ties count the way distancesMatrix() does, so two actors both unreachable
# from some third node counted as a false-positive match - invisible on the adjacency matrix
# (never contains RAND_MAX), only reachable via --similarity-input distances. Verified live
# impact before fixing: on this fixture, cell (D,F) [0-indexed (3,5)] read 0.75 pre-fix
# (false-positive similarity from shared unreachability) vs. 0.0 post-fix.
run_case_matrix \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  --similarity-measure jaccard --similarity-input distances \
  "${BASE_MATRIX}/TinyDisconnected_Undir_N6_E4__MATRIX__V8__FT2__W0_IW1_DI0__jaccard_distances.json"

# WS6.9: dissimilarity category (Graph::createMatrixDissimilarities(), previously never dumped
# into a baseline). Euclidean chosen as the default/most-common metric. Independently
# hand-verified: dist(A,D)=sqrt(2), dist(B,D)=sqrt(3) derived by hand from the adjacency rows
# (excluding the two diagonal columns per distancesMatrix()'s own diagonal=false rule), matching
# the dumped output exactly.
run_case_matrix \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  --dissimilarity-measure euclidean \
  "${BASE_MATRIX}/TinyDisconnected_Undir_N6_E4__MATRIX__V8__FT2__W0_IW1_DI0__euclidean_dissimilarity.json"

# VERTEX CONNECTIVITY (schema v9) - deliberately Tiny*/toy datasets only. The global mode's
# pairwise-minimum algorithm is O(n^2) local-connectivity computations in the worst case (see
# Graph::graphConnectivity()'s doc comment) - fine for a handful of nodes, not for the
# Benchmark_*/500-node datasets used elsewhere in this file.
run_case_vertex_connectivity \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  --conn-mode global \
  "${BASE_VCONN}/TinyPath_N3_E2__VCONN__V9__FT2__global.json"

run_case_vertex_connectivity \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  --conn-mode local --conn-source 1 --conn-target 3 \
  "${BASE_VCONN}/TinyPath_N3_E2__VCONN__V9__FT2__local_1_3.json"

run_case_vertex_connectivity \
  "${DATA}/TinyPath_N3_E2.paj" \
  2 \
  --conn-mode local --conn-source 1 --conn-target 2 \
  "${BASE_VCONN}/TinyPath_N3_E2__VCONN__V9__FT2__local_1_2_adjacent.json"

run_case_vertex_connectivity \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  --conn-mode global \
  "${BASE_VCONN}/TinyDisconnected_Undir_N6_E4__VCONN__V9__FT2__global.json"

run_case_vertex_connectivity \
  "${DATA}/TinyWeaklyConn_Dir_N3_E2.paj" \
  2 \
  --conn-mode global --connectivity-type weak \
  "${BASE_VCONN}/TinyWeaklyConn_Dir_N3_E2__VCONN__V9__FT2__global_weak.json"

run_case_vertex_connectivity \
  "${DATA}/TinyWeaklyConn_Dir_N3_E2.paj" \
  2 \
  --conn-mode global --connectivity-type strong \
  "${BASE_VCONN}/TinyWeaklyConn_Dir_N3_E2__VCONN__V9__FT2__global_strong.json"

run_case_vertex_connectivity \
  "${DATA}/TinyComplete_Undir_N4_E6.paj" \
  2 \
  --conn-mode global \
  "${BASE_VCONN}/TinyComplete_Undir_N4_E6__VCONN__V9__FT2__global.json"

# SIGNED (schema v10) - Johnson's-algorithm potentials / negative-cycle detection (WS18 P2).
# WeightedTies_Dir_N5_SigmaRegression is all-positive-weight (reused from #283's BC fixture) -
# potentials degenerate to all-zero here, which is the correct Bellman-Ford-from-virtual-source
# result on a graph with no negative edges, not a placeholder/weak case.
run_case_signed \
  "${DATA}/WeightedTies_Dir_N5_SigmaRegression.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/WeightedTies_Dir_N5_SigmaRegression__SIGNED__V10__FT2__W1_IW0.json"

run_case_signed \
  "${DATA}/WeightedTies_Dir_N5_SigmaRegression.graphml" \
  1 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/WeightedTies_Dir_N5_SigmaRegression__SIGNED__V10__FT1__W1_IW0.json"

# Isolates/disconnection coverage: two components, all-positive weights (potentials correctly
# all-zero, same reasoning as WeightedTies_Dir_N5_SigmaRegression above). distance_sum/BC/
# eccentricity values match this fixture's independently hand-verified distance-kernel baseline.
run_case_signed \
  "${DATA}/TinyDisconnectedWeighted_Dir_N5_E3.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/TinyDisconnectedWeighted_Dir_N5_E3__SIGNED__V10__FT2__W1_IW0.json"

# Signed_Dir_N4_NoCycle: mixed positive/negative edges, no negative cycle - pins non-trivial
# potentials (h = [1:0, 2:0, 3:-2, 4:0]), independently verified by hand and a standalone
# Bellman-Ford reimplementation. Covers all 7 supported formats - #285 (DL and Adjacency
# silently dropping negative-weight cells) meant this network had no .dl/.adj coverage until
# that fix landed; all 7 variants' potentials cross-checked identical to each other (labels
# aside) before being committed as baselines.
run_case_signed \
  "${DATA}/Signed_Dir_N4_NoCycle.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N4_NoCycle__SIGNED__V10__FT2__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N4_NoCycle.graphml" \
  1 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N4_NoCycle__SIGNED__V10__FT1__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N4_NoCycle.adj" \
  3 \
  -d " " -l 0 -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N4_NoCycle__SIGNED__V10__FT3__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N4_NoCycle.dot" \
  4 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N4_NoCycle__SIGNED__V10__FT4__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N4_NoCycle.dl" \
  5 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N4_NoCycle__SIGNED__V10__FT5__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N4_NoCycle.gml" \
  6 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N4_NoCycle__SIGNED__V10__FT6__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N4_NoCycle.wlst" \
  7 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N4_NoCycle__SIGNED__V10__FT7__W1_IW0.json"

# Signed_Dir_N3_NegCycle: A->B->C->A summing to -3 - pins negative_cycle_detected=true.
# Same independent verification (hand, Python, networkx) confirms the cycle; per-vertex
# potentials aren't meaningful once a cycle is found, so the kernel reports 0 for all of them.
run_case_signed \
  "${DATA}/Signed_Dir_N3_NegCycle.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N3_NegCycle__SIGNED__V10__FT2__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N3_NegCycle.graphml" \
  1 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N3_NegCycle__SIGNED__V10__FT1__W1_IW0.json"

# Structural balance (WS18 P4, #305). structural_balance is now part of every signed-kernel
# run's JSON (all baselines above were re-dumped to include it), so the directed
# Signed_Dir_N4_NoCycle case above already pins the undirected-only refusal path
# (balance_computed=false, all counts 0 - graphStructuralBalance() refuses cleanly on a
# directed graph). The two fixtures below cover the two meaningful undirected shapes:
# Signed_Undir_N4 has zero closed triads (degenerate all-open case, pins balance_ratio=0
# without division by zero), Signed_Undir_N6_Mixed has 13 closed triads spanning all 4 sign
# sub-types (+++/++-/+--/---) plus 7 open ones. Expected values independently verified against
# a from-scratch Python triad enumeration, not just self-consistency: balanced=7 unbalanced=6
# ratio=0.538 classes={+++:1 ++-:4 +--:6 ---:2}.
run_case_signed \
  "${DATA}/Signed_Undir_N4.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Undir_N4__SIGNED__V10__FT2__W1_IW0__balance_open.json"

run_case_signed \
  "${DATA}/Signed_Undir_N6_Mixed.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Undir_N6_Mixed__SIGNED__V10__FT2__W1_IW0.json"

# graphStructuralBalance() also refuses on an undirected graph with no negative-weight edge at
# all (every edge implicitly positive would trivially classify every closed triad as "+++",
# a misleading 100%-balanced result for a caller with no signed-network intent - see its own
# doc comment). Krackhardt_Kite_N10 is undirected and unweighted/unsigned, pinning this second
# refusal path distinctly from the directed-refusal case above.
run_case_signed \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 0 -x 0 \
  "${BASE_SIGNED}/Krackhardt_Kite_N10__SIGNED__V10__FT2__W0_IW0__balance_unsigned_refused.json"

# Clusterizability / two-faction test (WS18, #304). Distinct question from structural balance's
# per-triad ratio above: a graph can have zero closed triads and still fail this test, since full
# balance is a property of every cycle in the graph, not just 3-vertex ones - that's exactly what
# Signed_Undir_N4_Cycle_NotClusterizable pins (a 4-cycle A-B-C-D-A, signs +,+,+,-; only 4 of 6
# pairs tied, so structural_balance reports 0 closed triads, but clusterizability correctly finds
# it not clusterizable - the BFS/2-coloring walk hits a contradiction at D). Reuses
# Signed_Undir_N6_Mixed above for a second not-clusterizable case (mixed balanced/unbalanced
# triads). Signed_Undir_N6_TwoFactions is the positive case: two internally-positive triangles
# joined by all-negative cross edges, cleanly clusterizable into {A,B,C}=0, {D,E,F}=1. All three
# independently verified two ways: a from-scratch Python BFS/2-coloring script (not reusing any
# SocNetV logic), and cross-checked against an eigenvalue-based balance score from an outside
# package - exactly 1.0 on the clusterizable case, strictly below 1.0 on both not-clusterizable
# cases, confirming both methods agree on which side of the line each case falls.
run_case_signed \
  "${DATA}/Signed_Undir_N4_Cycle_NotClusterizable.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Undir_N4_Cycle_NotClusterizable__SIGNED__V10__FT2__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Undir_N6_TwoFactions.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Undir_N6_TwoFactions__SIGNED__V10__FT2__W1_IW0.json"

# Directed signed networks (WS18, #303): balance is read on the semicycles - direction ignored, one
# sign per pair; a pair with a positive tie one way and a negative tie the other has no sign
# ("conflicted"), and the triads containing it are "undefined".
# Signed_Dir_N6_Semicycle_Balanced: two factions {A,B,C}/{D,E,F} with one-way and mutual ties; 6
# closed triads (2 +++, 4 +--), all balanced, clusterizable. Signed_Dir_N6_Semicycle_Unbalanced: one
# conflicted pair (A<->D), 3 classified triads (+++, +--, ++-), 2 undefined, not clusterizable;
# also stored as GraphML and GML. Expected values from a from-scratch Python enumeration of the
# semigraph's triads and 2-colouring, not from SocNetV.
# Frustration index (WS18): Signed_Undir_N8_Frustration is two 4-actor friend groups joined by
# negative ties, with 3 ties of the wrong sign (two inside a group, one across): 18 ties, frustration
# index 3, weighted index 3 of total weight 33. Expected values from a brute-force search over all
# 2^7 splits in Python (and, for the whole 'signed' family, 300 random networks - directed, weighted,
# with conflicted pairs - matched against it), not from SocNetV.
run_case_signed \
  "${DATA}/Signed_Undir_N8_Frustration.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Undir_N8_Frustration__SIGNED__V10__FT2__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N6_Semicycle_Balanced.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N6_Semicycle_Balanced__SIGNED__V10__FT2__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N6_Semicycle_Unbalanced.paj" \
  2 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N6_Semicycle_Unbalanced__SIGNED__V10__FT2__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N6_Semicycle_Unbalanced.graphml" \
  1 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N6_Semicycle_Unbalanced__SIGNED__V10__FT1__W1_IW0.json"

run_case_signed \
  "${DATA}/Signed_Dir_N6_Semicycle_Unbalanced.gml" \
  6 \
  -w 1 -x 0 \
  "${BASE_SIGNED}/Signed_Dir_N6_Semicycle_Unbalanced__SIGNED__V10__FT6__W1_IW0.json"

# GDELT (schema v11) - GKG co-mention networks (WS20). The synthetic fixture covers a duplicate
# URL, a single-entity article, a repeated name, a name containing a comma, an oversized article,
# a short row, CRLF line ends, and tones that are empty or not numeric. Expected values were
# recomputed outside SocNetV by two independent implementations before these baselines were
# committed. The zip fixtures in src/data/gdelt_zip/ (see scripts/make_gdelt_zip_fixtures.py) are
# run through the zip reader in the first case; valid.zip is also loaded as a network and must
# equal the CSV case.
GDELT_FIXTURE="${DATA}/GDELT_GKG_Synthetic.gkg.csv"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-zip-dir "${DATA}/gdelt_zip" \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__persons.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-min-weight 2 \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__persons_minw2.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-max-entities 4 \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__persons_max4.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-entity organizations \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__organizations.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-entity themes \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__themes.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-entity locations \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__locations.json"
run_case_gdelt "${DATA}/gdelt_zip/valid.zip" 10 \
  "${BASE_GDELT}/valid_zip__GDELT__V11__FT10__persons.json"
# Slot file names across a year end, a leap day and a non-leap February end; an empty window; and
# the newest slot read from the index fixtures in src/data/gdelt_feed/. Expected values were
# recomputed with an independent date library.
# Several files in one network: two parts of the synthetic file that overlap on one row (the
# network must equal the single-file one, in either order), a zip read as the second file, an
# unreadable second file (skipped, counted in the network name), and two slot-named zips (the
# time window goes into the network name). Tone coloring on the single file.
GDELT_PART1="${DATA}/GDELT_GKG_Synthetic_part1.gkg.csv"
GDELT_PART2="${DATA}/GDELT_GKG_Synthetic_part2.gkg.csv"
run_case_gdelt "${GDELT_PART1}" 10 --gdelt-add-file "${GDELT_PART2}" \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__multi_part1_part2.json"
run_case_gdelt "${GDELT_PART2}" 10 --gdelt-add-file "${GDELT_PART1}" \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__multi_part2_part1.json"
run_case_gdelt "${GDELT_PART1}" 10 --gdelt-add-file "${DATA}/gdelt_zip/valid.zip" \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__multi_part1_zip.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-add-file "${DATA}/gdelt_zip/truncated.zip" \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__multi_unreadable_file.json"
run_case_gdelt "${DATA}/gdelt_slots/20261211180000.gkg.csv.zip" 10 \
  --gdelt-add-file "${DATA}/gdelt_slots/20261211181500.gkg.csv.zip" \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__multi_slot_window.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-color-by-tone \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__color_by_tone.json"

run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-slots 20261231234500,6 \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__slots_year_rollover.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-slots 20280228233100,4 \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__slots_leap_day.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-slots 20270228234500,3 \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__slots_february.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-slots 20261211181500,0 \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__slots_zero.json"
run_case_gdelt "${GDELT_FIXTURE}" 10 --gdelt-index-dir "${DATA}/gdelt_feed" \
  "${BASE_GDELT}/GDELT_GKG_Synthetic__GDELT__V11__FT10__index_files.json"

# GDELT event files (-f 11): actor networks. One synthetic file whose rows cover both directions,
# role codes under a country, a mean Goldstein of exactly 0, a missing actor, a self event, a
# repeated event id, non-numeric fields and an unreadable line. Expected values were recomputed
# with an independent implementation of the rules (see docs/SOCNETV_CLI_REGRESSION_TOOL.md).
EV_FIXTURE="${DATA}/GDELT_Events_Synthetic.export.CSV"
EV_PART1="${DATA}/GDELT_Events_Synthetic_part1.export.CSV"
EV_PART2="${DATA}/GDELT_Events_Synthetic_part2.export.CSV"
BASE_EV="${BASE_GDELT}/GDELT_Events_Synthetic__GDELT__V11__FT11"
run_case_gdelt "${EV_FIXTURE}" 11 "${BASE_EV}__default.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-weight goldstein "${BASE_EV}__goldstein.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-actors country "${BASE_EV}__country.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-undirected "${BASE_EV}__undirected.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-event-class cooperation "${BASE_EV}__cooperation.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-event-class conflict "${BASE_EV}__conflict.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-root-only "${BASE_EV}__root_only.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-min-weight 2 "${BASE_EV}__minw2.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-weight goldstein --gdelt-color-by-goldstein \
  "${BASE_EV}__color_by_goldstein.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-actors country --gdelt-undirected --gdelt-weight goldstein \
  "${BASE_EV}__country_undirected_goldstein.json"
run_case_gdelt "${EV_FIXTURE}" 11 --gdelt-event-class conflict --gdelt-root-only --gdelt-min-weight 2 \
  "${BASE_EV}__conflict_root_minw2.json"
run_case_gdelt "${EV_PART1}" 11 --gdelt-add-file "${EV_PART2}" "${BASE_EV}__multi_part1_part2.json"
run_case_gdelt "${EV_PART2}" 11 --gdelt-add-file "${EV_PART1}" "${BASE_EV}__multi_part2_part1.json"
run_case_gdelt "${EV_PART1}" 11 --gdelt-add-file "${DATA}/gdelt_zip/truncated.zip" \
  "${BASE_EV}__multi_unreadable_file.json"
run_case_gdelt "${DATA}/gdelt_event_slots/20261211180000.export.CSV.zip" 11 \
  --gdelt-add-file "${DATA}/gdelt_event_slots/20261211181500.export.CSV.zip" \
  "${BASE_EV}__multi_slot_window.json"

# CONCURRENCY STRESS (#312). The parallel degree centralities run one worker per vertex and, with
# dropIsolates on, every worker asks every vertex whether it is isolated. A shared-state race
# there is rare on a 4-vertex network (about 1 run in 120) but shows up in about 1 run in 4 on
# this 40-vertex one (20 isolates), so STRESS_RUNS=30 misses it well under 0.1% of the time.
#
# Self-consistency check, not a golden baseline: the reference is dumped on this machine at
# the start, so last-digit floating-point differences between platforms cannot fail it. The
# network's degree values were checked independently (from-scratch script, 0 mismatches).
run_stress_prominence() {
  local input="$1"
  local runs="${STRESS_RUNS:-30}"
  local ref bad=0 i out
  ref="$(mktemp)"

  echo "==> stress: ${runs} runs of $(basename "$input") (dropIsolates), results must not vary"
  if ! "$CLI" --kernel prominence -i "$input" -f 2 -w 1 -x 1 -k 1 --dump-json "$ref" >/dev/null 2>&1; then
    echo "[FAIL] stress reference run failed: $(basename "$input")"
    FAILS=$((FAILS+1))
    rm -f "$ref"
    return
  fi
  for ((i = 1; i <= runs; i++)); do
    if ! out="$("$CLI" --kernel prominence -i "$input" -f 2 -w 1 -x 1 -k 1 --compare-json "$ref" 2>&1)"; then
      bad=$((bad+1))
      echo "$out" | grep MISMATCH | head -2
    fi
  done
  rm -f "$ref"
  if (( bad )); then
    echo "[FAIL] stress: $(basename "$input") gave differing results in ${bad} of ${runs} runs"
    FAILS=$((FAILS+1))
  fi
}

if (( ! UPDATE )); then
  run_stress_prominence "${DATA}/Stress_Isolates_Undir_N40.paj"
fi

# File format registry (WS8): entries match the FileType enum and Graph's export support, and file
# names map to the formats the Import dialogs and the extension chain expect. Needs no baseline.
if (( ! UPDATE )); then
  echo "==> format registry self-check"
  if ! "$CLI" --check-formats -i "${DATA}/TinyGraphML_Dir_N3.graphml" -f 1 --detect-data-dir "${DATA}"; then
    echo "[FAIL] format registry self-check"
    FAILS=$((FAILS+1))
  fi
fi

# COMMUNITY (schema v13) - Louvain communities and their modularity (#258). The method visits the
# actors in vertex order and settles ties by the lowest community number, so the partition is exact.
# Independently verified on every case below, and on 6 more, outside SocNetV: the modularity of
# the partition agrees with an independent computation to 1e-9, every community is connected, the
# modularity is within the range of 200 runs of another Louvain implementation, the optimum found
# by trying every partition is reached on the 6 networks of up to 10 actors, and the exact partition
# agrees with a separate from-scratch implementation of the same rules. The signed network is
# refused (computed false). The directed networks are read as undirected, adding the two directions.
run_case_community \
  "${DATA}/TinyCommunities_Undir_N6_E7.paj" \
  2 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/TinyCommunities_Undir_N6_E7__COMM__V13__FT2__W0_R1.json"

run_case_community \
  "${DATA}/TinyCommunitiesWeightedLoop_Undir_N5_E6.paj" \
  2 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/TinyCommunitiesWeightedLoop_Undir_N5_E6__COMM__V13__FT2__W0_R1.json"

run_case_community \
  "${DATA}/TinyCommunitiesWeightedLoop_Undir_N5_E6.paj" \
  2 \
  -w 1 --resolution 1 \
  "${BASE_COMM}/TinyCommunitiesWeightedLoop_Undir_N5_E6__COMM__V13__FT2__W1_R1.json"

run_case_community \
  "${DATA}/TinyCommunitiesWeightedLoop_Undir_N5_E6.paj" \
  2 \
  -w 1 --resolution 0.5 \
  "${BASE_COMM}/TinyCommunitiesWeightedLoop_Undir_N5_E6__COMM__V13__FT2__W1_R0p5.json"

run_case_community \
  "${DATA}/TinyDisconnected_Undir_N6_E4.paj" \
  2 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/TinyDisconnected_Undir_N6_E4__COMM__V13__FT2__W0_R1.json"

run_case_community \
  "${DATA}/TinyDisconnected_DirScc_N8_E9.paj" \
  2 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/TinyDisconnected_DirScc_N8_E9__COMM__V13__FT2__W0_R1.json"

run_case_community \
  "${DATA}/Signed_Undir_N4_Cycle_NotClusterizable.paj" \
  2 \
  -w 1 --resolution 1 \
  "${BASE_COMM}/Signed_Undir_N4_Cycle_NotClusterizable__COMM__V13__FT2__W1_R1.json"

run_case_community \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/Krackhardt_Kite_N10__COMM__V13__FT2__W0_R1.json"

run_case_community \
  "${DATA}/Krackhardt_Kite_N10.paj" \
  2 \
  -w 0 --resolution 2 \
  "${BASE_COMM}/Krackhardt_Kite_N10__COMM__V13__FT2__W0_R2.json"

run_case_community \
  "${DATA}/Girvan_Newman_American_College_Football.gml" \
  6 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/Girvan_Newman_American_College_Football__COMM__V13__FT6__W0_R1.json"

run_case_community \
  "${DATA}/Girvan_Newman_American_College_Football.gml" \
  6 \
  -w 0 --resolution 0.5 \
  "${BASE_COMM}/Girvan_Newman_American_College_Football__COMM__V13__FT6__W0_R0p5.json"

run_case_community \
  "${DATA}/Girvan_Newman_American_College_Football.gml" \
  6 \
  -w 0 --resolution 2 \
  "${BASE_COMM}/Girvan_Newman_American_College_Football__COMM__V13__FT6__W0_R2.json"

run_case_community \
  "${DATA}/Lusseau_Dolphins_Doubtful_Sound.gml" \
  6 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/Lusseau_Dolphins_Doubtful_Sound__COMM__V13__FT6__W0_R1.json"

run_case_community \
  "${DATA}/Krebs_Political_Books_Copurchasing.gml" \
  6 \
  -w 0 --resolution 1 \
  "${BASE_COMM}/Krebs_Political_Books_Copurchasing__COMM__V13__FT6__W0_R1.json"

run_case_community \
  "${DATA}/Knuth_Les_Miserables_Coappearances.gml" \
  6 \
  -w 1 --resolution 1 \
  "${BASE_COMM}/Knuth_Les_Miserables_Coappearances__COMM__V13__FT6__W1_R1.json"

run_case_community \
  "${DATA}/Watts_Strogatz_CElegans_Neural_Network.gml" \
  6 \
  -w 1 --resolution 1 \
  "${BASE_COMM}/Watts_Strogatz_CElegans_Neural_Network__COMM__V13__FT6__W1_R1.json"

run_case_community \
  "${DATA}/Newman_Network_Scientists_Coauthorship.gml" \
  6 \
  -w 1 --resolution 1 \
  "${BASE_COMM}/Newman_Network_Scientists_Coauthorship__COMM__V13__FT6__W1_R1.json"

# Format detection (schema v12, WS8 W8.7). The kernel reads the manifest of known formats, not a
# network. The labels in the manifest are themselves checked by loading every file with every -f.
BASE_FORMAT_DETECT="${ROOT_DIR}/src/tools/baselines/format_detect"
echo "==> format_detect__V12.json"
if (( UPDATE )); then
  "$CLI" --kernel format_detect -i "${BASE_FORMAT_DETECT}/manifest.tsv" --dump-json "${BASE_FORMAT_DETECT}/format_detect__V12.json" || true
else
  if ! "$CLI" --kernel format_detect -i "${BASE_FORMAT_DETECT}/manifest.tsv" --compare-json "${BASE_FORMAT_DETECT}/format_detect__V12.json"; then
    echo "[FAIL] format_detect__V12.json"
    FAILS=$((FAILS+1))
  fi
  if command -v python3 >/dev/null 2>&1; then
    echo "==> format_detect manifest labels"
    if labels_out=$(SOCNETV_CLI="$CLI" python3 -I "${ROOT_DIR}/scripts/format_detect_loads_as.py" --check); then
      echo "$labels_out" | tail -1
    else
      echo "$labels_out" | grep -E "NOT LOADABLE|DIFFERS|LABEL_FAILURES"
      echo "[FAIL] format_detect manifest labels"
      FAILS=$((FAILS+1))
    fi
    # An independent classifier (Python, no shared code) must agree with the labels, the kernel's
    # top candidate for each file, and the CLI on run-time variants of every file.
    echo "==> format_detect independent classifier"
    if indep_out=$(SOCNETV_CLI="$CLI" python3 -I "${ROOT_DIR}/scripts/format_detect_independent.py"); then
      echo "$indep_out" | tail -3
    else
      echo "$indep_out" | tail -25
      echo "[FAIL] format_detect independent classifier"
      FAILS=$((FAILS+1))
    fi
  fi
fi

echo
if (( UPDATE )); then
  echo "[UPDATE] All registered baselines regenerated. Review the diff before committing."
  exit 0
fi
if [[ "$FAILS" -eq 0 ]]; then
  echo "[OK] All golden comparisons passed."
  exit 0
else
  echo "[ERROR] Golden comparisons failed: $FAILS case(s)."
  exit 1
fi