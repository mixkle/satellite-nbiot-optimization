#!/usr/bin/env bash
# Usage: ./scripts/run.sh [sweep] [sim_time_s] [warmup_time_s] [run] [output_dir]

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EXPERIMENT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
NS3_DIR="$EXPERIMENT_DIR/ns-3"

SWEEP="${1:-ut}"
SIM_TIME="${2:-120}"
WARMUP_TIME="${3:-30}"
RUN="${4:-1}"
OUTPUT_DIR="${5:-$EXPERIMENT_DIR/results/generated}"

if [[ ! -d "$NS3_DIR/contrib/satellite/data/scenarios/geo-33E" ]]; then
    echo "Missing SNS3 data. Run $SCRIPT_DIR/fetch_sns3_data.sh first." >&2
    exit 1
fi

mkdir -p "$OUTPUT_DIR"
cd "$NS3_DIR"

./ns3 configure --enable-modules=satellite,traffic --disable-examples
./ns3 build sat-acb-ecl-sim
./ns3 run "sat-acb-ecl-sim --simTime=$SIM_TIME --warmupTime=$WARMUP_TIME --sweepVar=$SWEEP --run=$RUN --outDir=$OUTPUT_DIR"

python3 "$EXPERIMENT_DIR/analysis/plot_results.py" \
    --sweep "$SWEEP" \
    --outdir "$OUTPUT_DIR" \
    --figdir "$OUTPUT_DIR"
