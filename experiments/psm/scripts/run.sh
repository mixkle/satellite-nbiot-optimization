#!/usr/bin/env bash
# Usage: ./scripts/run.sh [num_seeds] [sim_hours] [num_ues] [output_dir]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EXPERIMENT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
NS3_DIR="$EXPERIMENT_DIR/ns-3"

NUM_SEEDS="${1:-3}"
SIM_HOURS="${2:-6}"
NUM_UES="${3:-5}"
OUTPUT_DIR="${4:-$EXPERIMENT_DIR/results/generated}"
SIM_TIME="${SIM_HOURS}h"

mkdir -p "$OUTPUT_DIR"
cd "$NS3_DIR"

echo "=== Building ns-3 ==="
./waf configure 2>&1 | tail -5
./waf build 2>&1 | tail -10

echo "=== Running simulations ==="
mkdir -p "$OUTPUT_DIR"

STRATEGIES=(0 1 2 3 4)
STRAT_NAMES=("mida" "conservative" "aggressive" "oracle" "moderate")

for strat in "${STRATEGIES[@]}"; do
  sname="${STRAT_NAMES[$strat]}"
  echo "--- Strategy: $sname ---"
  for seed in $(seq 1 $NUM_SEEDS); do
    echo "  seed=$seed ..."
    ./waf --run "psm-mida-sim \
      --strategy=$strat \
      --simTime=$SIM_TIME \
      --numUes=$NUM_UES \
      --seed=$seed \
      --outputDir=$OUTPUT_DIR"
  done
done

echo "=== Generating plots ==="
python3 "$EXPERIMENT_DIR/analysis/plot_results.py" --output-dir "$OUTPUT_DIR"

echo "=== Done. Results in $OUTPUT_DIR/ ==="
