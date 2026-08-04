# MSG3 repetition optimization

## Paper mapping

This directory contains the artifact for the MSG3 repetition optimization in Section 5 of [*Exploring the Initial Performance of NB-IoT NTN over GEO: Measurement and Analysis*](<../../Exploring the Initial Performance of NB-IoT NTN over GEO Measurement and.pdf>).

The archived outputs correspond to:

- Figure 13: RACH energy (`results/reference/fig1_energy_comparison.*`)
- Figure 14: RACH success rate (`results/reference/fig2_success_rate.*`)
- Figure 15: assigned MSG3 repetitions (`results/reference/fig3_msg3_reps.*`)

## Dependencies and Installation

The checked environment is Ubuntu 22.04 with GCC/G++ 11.4, Python 3.10, and ns-3.32. Install the build tools and Python plotting packages:

```bash
sudo apt update
sudo apt install build-essential pkg-config python3 python3-pip
python3 -m pip install -r ../../requirements.txt
```

The `ns-3/` directory contains the required ns-3.32 and LENA-NB source snapshot for this experiment. No separate ns-3 checkout is required.

## Get Started

Run all 12 scenarios and generate the plots:

```bash
cd /path/to/satellite-nbiot-optimization/experiments/msg3
./scripts/run.sh
```

The script accepts:

```text
./scripts/run.sh [num_ues] [seed] [run] [output_dir]
```

The default command uses 100 UEs, seed 42, run 42, and writes CSV files and plots to `results/generated/`.

For a single scenario:

```bash
cd ns-3
./waf configure
./waf --run "sat-nbiot-msg3-opt --ecl=2 --msg3Strategy=adaptive --nUes=100 --seed=42 --run=42 --outputDir=../results/generated/smoke"
```

The supported ECL values are `0`, `1`, and `2`. The supported strategies are `r4`, `r32`, `r128`, and `adaptive`. Generated outputs should remain under `results/generated/`.
