# Access Class Barring optimization

## Paper mapping

This directory contains the artifact for the dynamic ACB optimization in Section 5 of [*Exploring the Initial Performance of NB-IoT NTN over GEO: Measurement and Analysis*](<../../Exploring the Initial Performance of NB-IoT NTN over GEO Measurement and.pdf>).

The archived UT-count sweep provides the outputs for:

- Figure 19: collision rate (`results/reference/fig_collision_ut.*`)
- Figure 20: successful accesses (`results/reference/fig_throughput_ut.*`)
- Figure 21: ACB-factor convergence (`results/reference/fig_convergence_ut120.*`)

## Dependencies and Installation

The checked environment is Ubuntu 22.04 with GCC/G++ 11.4, CMake, Git, Python 3.10, and ns-3.45. Install the build tools and SNS3's XML dependency:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build git pkg-config libxml2-dev python3 python3-pip
python3 -m pip install -r ../../requirements.txt
```

The `ns-3/` directory already contains the pinned ns-3, satellite, traffic, and stats source snapshots. The scenario data is intentionally downloaded separately.

## Data Preparation

Before the first run, fetch the pinned SNS3 data checkout:

```bash
cd /path/to/satellite-nbiot-optimization/experiments/acb
./scripts/fetch_sns3_data.sh
```

The script checks out `sns3-data` revision `4200675` into `ns-3/contrib/satellite/data/`. The download requires several gigabytes of disk space and network access. The script refuses to overwrite an existing data directory.

## Get Started

Run the UT-count sweep used for the archived paper figures:

```bash
cd /path/to/satellite-nbiot-optimization/experiments/acb
./scripts/run.sh ut 120 30 1
```

The arguments are:

```text
./scripts/run.sh [sweep] [sim_time_s] [warmup_time_s] [run] [output_dir]
```

The supported sweep names are `ut`, `interval`, and `pktsize`. Results and generated figures are written to `results/generated/` by default.

For a short build and smoke run after data preparation:

```bash
./scripts/run.sh ut 10 5 1 results/generated/smoke
```
