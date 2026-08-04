# PSM T3324 optimization

## Paper mapping

This directory contains the artifact for the PSM optimization in Section 5 of [*Exploring the Initial Performance of NB-IoT NTN over GEO: Measurement and Analysis*](<../../Exploring the Initial Performance of NB-IoT NTN over GEO Measurement and.pdf>).

The archived outputs correspond to:

- Figure 16: downlink delivery ratio (`results/reference/fig1_ddr.*`)
- Figure 17: energy consumption (`results/reference/fig2_energy.*`)
- Figure 18: T3324 evolution (`results/reference/fig3_t3324_evolution.*`)

## Dependencies and Installation

The checked environment is Ubuntu 22.04 with GCC/G++ 11.4, Python 3.10, and ns-3.32. Install the build tools and Python plotting packages:

```bash
sudo apt update
sudo apt install build-essential pkg-config python3 python3-pip
python3 -m pip install -r ../../requirements.txt
```

The `ns-3/` directory contains the required ns-3.32, LENA-NB, and Winner+ source snapshot for this experiment.

## Get Started

Run the complete default experiment from this directory:

```bash
cd /path/to/satellite-nbiot-optimization/experiments/psm
./scripts/run.sh
```

The default command builds ns-3, runs five strategies with three seeds over six simulated hours and five UEs, and writes plots and CSV files to `results/generated/`.

The script accepts:

```text
./scripts/run.sh [num_seeds] [sim_hours] [num_ues] [output_dir]
```

For a short single-strategy check:

```bash
cd ns-3
./waf configure
./waf --run "psm-mida-sim --strategy=2 --simTime=120s --numUes=1 --seed=1 --outputDir=../results/generated/smoke"
```

The strategy identifiers are `0` MIDA, `1` conservative, `2` aggressive, `3` oracle, and `4` moderate. Generated outputs should remain under `results/generated/`.
