#!/usr/bin/env bash
# Usage: ./scripts/run.sh [num_ues] [seed] [run] [output_dir]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EXPERIMENT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
NS3_DIR="$EXPERIMENT_DIR/ns-3"

NUES="${1:-100}"
SEED="${2:-42}"
RUN="${3:-42}"
OUTPUT_DIR="${4:-$EXPERIMENT_DIR/results/generated}"

mkdir -p "$OUTPUT_DIR"
cd "$NS3_DIR"

./waf configure
./waf build

for ecl in 0 1 2; do
    for strategy in r4 r32 r128 adaptive; do
        echo "Running ECL${ecl} strategy=${strategy}"
        ./waf --run "sat-nbiot-msg3-opt --ecl=${ecl} --msg3Strategy=${strategy} --nUes=${NUES} --seed=${SEED} --run=${RUN} --outputDir=${OUTPUT_DIR}"
    done
done
echo "All 12 simulations complete."
python3 "$EXPERIMENT_DIR/analysis/plot_results.py" --input-dir "$OUTPUT_DIR" --output-dir "$OUTPUT_DIR"
