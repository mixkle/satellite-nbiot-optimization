# Satellite NB-IoT optimization simulations

This repository contains the simulation artifacts for Section 5, **"Implications for NB-IoT NTN Design,"** of the accepted paper [*Exploring the Initial Performance of NB-IoT NTN over GEO: Measurement and Analysis*](<Exploring the Initial Performance of NB-IoT NTN over GEO Measurement and.pdf>). The three artifacts evaluate PSM T3324 adaptation, MSG3 repetition selection, and Access Class Barring (ACB). They share a common outer layout but retain separate ns-3 trees because they use different ns-3 versions and extensions.

## Paper-to-code mapping

Section 5 presents the three designs consecutively rather than as numbered subsections:

| Section 5 design | Repository artifact | Paper outputs | Archived artifact outputs |
|---|---|---|---|
| Adaptive MSG3 repetition selection from estimated MSG1 receive power | [`experiments/msg3/`](experiments/msg3/) | Figures 13-15 | `results/reference/fig1_*`, `fig2_*`, and `fig3_*` |
| MIDA feedback controller for PSM timer T3324 | [`experiments/psm/`](experiments/psm/) | Figures 16-18 | `results/reference/fig1_ddr.*`, `fig2_energy.*`, and `fig3_t3324_evolution.*` |
| Collision-feedback-driven dynamic ACB | [`experiments/acb/`](experiments/acb/) | Figures 19-21 | `results/reference/fig_collision_ut.*`, `fig_throughput_ut.*`, and `fig_convergence_ut120.*` |

## Repository layout

```text
data/                        # measurement datasets
├── concurrency/
├── interval/
├── ping/
├── psm/
├── raw/
│   ├── skylo/
│   └── tiantong/
└── wave_uplink/
experiments/
├── psm/
│   ├── README.md
│   ├── analysis/
│   ├── data/
│   ├── ns-3/
│   ├── results/{reference,generated}/
│   └── scripts/
├── msg3/                 # same layout, without data/
└── acb/                  # also contains the SNS3 data fetch script
```

`data/` contains the processed and raw measurement data. The raw datasets are grouped by the Skylo and Tiantong systems.

`results/reference/` contains archived results used during paper preparation. New runs go to the ignored `results/generated/` directory.

## Environment

The code was checked in this workspace with Ubuntu 22.04, GCC/G++ 11.4, CMake 3, and Python 3.10. Plotting dependencies can be installed with:

```bash
python3 -m pip install -r requirements.txt
```

Each experiment is run from its own directory:

```bash
cd experiments/psm && ./scripts/run.sh
cd experiments/msg3 && ./scripts/run.sh
cd experiments/acb && ./scripts/fetch_sns3_data.sh && ./scripts/run.sh
```

## Provenance

The source snapshots preserve upstream licenses and copyright headers. Dependency revisions and unresolved provenance items are listed in `THIRD_PARTY.md`. Build products, logs, caches, and generated results are excluded by `.gitignore`.

## Citation

When using this artifact, cite the associated paper, accepted to the 24th USENIX Symposium on Networked Systems Design and Implementation (NSDI 2027):

> Xiong Wang, Yumin Du, Bin Gu, Zheng Lin, Xiaoyang Li, Yi Gong, Wei Gong, and Linghe Kong. "Exploring the Initial Performance of NB-IoT NTN over GEO: Measurement and Analysis." In *24th USENIX Symposium on Networked Systems Design and Implementation (NSDI 27)*, 2027. To appear.

```bibtex
@inproceedings{wang2027exploring,
  author    = {Xiong Wang and Yumin Du and Bin Gu and Zheng Lin and
               Xiaoyang Li and Yi Gong and Wei Gong and Linghe Kong},
  title     = {Exploring the Initial Performance of {NB-IoT NTN} over
               {GEO}: Measurement and Analysis},
  booktitle = {24th USENIX Symposium on Networked Systems Design and
               Implementation (NSDI 27)},
  year      = {2027},
  note      = {To appear}
}
```
