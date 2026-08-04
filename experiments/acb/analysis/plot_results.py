#!/usr/bin/env python3
"""
plot_acb.py — Paper-quality figures for satellite IoT ACB comparison.

Reads acb_summary_<sweepVar>.csv from results/ directory.
Generates figures comparing: No ACB vs Static ACB vs Dynamic ACB.

Usage:
    python3 plot_acb.py --sweep ut
    python3 plot_acb.py --sweep interval
    python3 plot_acb.py --sweep pktsize
    python3 plot_acb.py --sweep all
"""

import argparse
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.ticker as mticker
import numpy as np
import pandas as pd

plt.rcParams.update({
    "font.family":    "Arial",
    # "font.serif":     ["Times New Roman", "DejaVu Serif"],
    "font.size":      12,
    "axes.labelsize": 14,
    "legend.fontsize":14,
    "xtick.labelsize":14,
    "ytick.labelsize":14,
    "lines.linewidth":2,
    "lines.markersize":8,
    "figure.dpi":     300,
    "pdf.fonttype":   42,
})

# FIG_W, FIG_H = 3.5, 2.5       4, 2.2
FIG_W, FIG_H = 5, 3

# MODES   = ["none", "static", "dynamic_p", "dynamic_step"]
MODES   = ["none", "static", "dynamic_p"]
# LABELS  = {"none": "No ACB", "static": "Static ACB", "dynamic_p": "Dynamic ACB (P-ctrl)", "dynamic_step": "Dynamic ACB (Step)"}
LABELS  = {"none": "No ACB", "static": "Static ACB", "dynamic_p": "Dynamic ACB"}
COLORS  = {"none": "#4878CF", "static": "#6ACC65", "dynamic_p": "#D65F5F", "dynamic_step": "#E07A10"}
MARKERS = {"none": "o",       "static": "s",        "dynamic_p": "^",       "dynamic_step": "D"}


def load(outdir, sweep):
    path = os.path.join(outdir, f"acb_summary_{sweep}.csv")
    if not os.path.exists(path):
        sys.exit(f"[ERROR] {path} not found.")
    return pd.read_csv(path)


def plot_sweep(df, x_col, x_label, title_suffix, outpath):
    """Line plot: collision rate vs x_col, one line per ACB mode."""
    fig, ax = plt.subplots(figsize=(FIG_W, FIG_H))

    for mode in MODES:
        sub = df[df.acb_mode == mode].sort_values(x_col)
        ax.plot(sub[x_col], sub.collision_rate,
                color=COLORS[mode], marker=MARKERS[mode],
                label=LABELS[mode])

    ax.set_xlabel(x_label)
    ax.set_ylabel("Collision Rate")
    ax.set_ylim(bottom=0)
    ax.yaxis.set_major_formatter(mticker.FormatStrFormatter("%.2f"))
    ax.legend(loc="upper left")
    ax.grid(linestyle="--", linewidth=1, alpha=0.6)
    ax.set_axisbelow(True)
    fig.tight_layout()
    fig.savefig(outpath, bbox_inches="tight")
    fig.savefig(outpath.replace(".pdf", ".png"), bbox_inches="tight")
    plt.close(fig)
    print(f"Saved {outpath}")


def plot_throughput(df, x_col, x_label, outpath):
    """Line plot: successful accesses vs x_col."""
    fig, ax = plt.subplots(figsize=(FIG_W, FIG_H))

    for mode in MODES:
        sub = df[df.acb_mode == mode].sort_values(x_col)
        ax.plot(sub[x_col], sub.successes,
                color=COLORS[mode], marker=MARKERS[mode],
                label=LABELS[mode])

    ax.set_xlabel(x_label)
    ax.set_ylabel("Successful Accesses")
    ax.set_ylim(bottom=0)
    ax.legend(loc="lower right")
    ax.grid(linestyle="--", linewidth=1, alpha=0.6)
    ax.set_axisbelow(True)
    fig.tight_layout()
    fig.savefig(outpath, bbox_inches="tight")
    fig.savefig(outpath.replace(".pdf", ".png"), bbox_inches="tight")
    plt.close(fig)
    print(f"Saved {outpath}")


def plot_timeseries(outdir, figdir, sweep_label):
    """ACB factor convergence: compare P-controller vs Step controller."""
    path_p    = os.path.join(outdir, f"ts_{sweep_label}_dynamic_p.csv")
    path_step = os.path.join(outdir, f"ts_{sweep_label}_dynamic_step.csv")
    if not os.path.exists(path_p):
        print(f"[WARN] {path_p} not found, skipping convergence plot.")
        return

    fig, ax1 = plt.subplots(figsize=(FIG_W, FIG_H))
    ax2 = ax1.twinx()

    ts_p = pd.read_csv(path_p)
    ax1.plot(ts_p.time_s, ts_p.acb_factor,    color=COLORS["dynamic_p"],   label="ACB factor")  # (P-ctrl)
    ax2.plot(ts_p.time_s, ts_p.collision_rate, color=COLORS["none"],   label="Collision rate",   # (P-ctrl)
             linestyle="--")

    # if os.path.exists(path_step):
    #     ts_s = pd.read_csv(path_step)
    #     ax1.plot(ts_s.time_s, ts_s.acb_factor,    color=COLORS["dynamic_step"], label="ACB factor (Step)",
    #              linestyle="-.")
    #     ax2.plot(ts_s.time_s, ts_s.collision_rate, color=COLORS["dynamic_step"], label="Collision rate (Step)",
    #              linestyle=":")

    ax1.set_xlabel("Time (s)")
    ax1.set_ylabel("ACB Barring Factor $p$", color=COLORS["dynamic_p"])
    ax2.set_ylabel("Collision Rate",          color=COLORS["none"])
    ax1.tick_params(axis="y", labelcolor=COLORS["dynamic_p"])
    ax2.tick_params(axis="y", labelcolor=COLORS["none"])
    ax1.set_ylim(0, 1.19)
    ax2.set_ylim(0, 0.49)

    lines1, labels1 = ax1.get_legend_handles_labels()
    lines2, labels2 = ax2.get_legend_handles_labels()
    ax1.legend(lines1 + lines2, labels1 + labels2, loc="upper center", fontsize=11, ncol=2)
    ax1.grid(linestyle="--", linewidth=0.5, alpha=0.5)

    fig.tight_layout()
    out = os.path.join(figdir, f"fig_convergence_{sweep_label}.pdf")
    fig.savefig(out, bbox_inches="tight")
    fig.savefig(out.replace(".pdf", ".png"), bbox_inches="tight")
    plt.close(fig)
    print(f"Saved {out}")


SWEEP_CONFIGS = {
    "ut":       ("ut_count",    "Number of UTs"),
    "interval": ("interval_ms", "Packet Interval (ms)"),
    "pktsize":  ("pkt_size",    "Packet Size (bytes)"),
}


def run_sweep(sweep, outdir, figdir):
    if sweep not in SWEEP_CONFIGS:
        print(f"[WARN] Unknown sweep '{sweep}', skipping.")
        return
    x_col, x_label = SWEEP_CONFIGS[sweep]
    df = load(outdir, sweep)

    plot_sweep(df, x_col, x_label, sweep,
               os.path.join(figdir, f"fig_collision_{sweep}.pdf"))
    plot_throughput(df, x_col, x_label,
                    os.path.join(figdir, f"fig_throughput_{sweep}.pdf"))

    # Convergence plot for the highest-load point
    if sweep == "ut":
        highest = str(df.ut_count.max())
        plot_timeseries(outdir, figdir, f"ut{highest}")
    elif sweep == "interval":
        lowest = str(df.interval_ms.min())
        plot_timeseries(outdir, figdir, f"iv{lowest}")
    elif sweep == "pktsize":
        largest = str(df.pkt_size.max())
        plot_timeseries(outdir, figdir, f"ps{largest}")


def plot_combined(outdir, figdir, sweeps):
    """Combine all subplots into one PDF: 3 rows (ut/interval/pktsize) x 3 cols (collision/throughput/convergence)."""
    from matplotlib.backends.backend_pdf import PdfPages

    # Collect axes data
    row_configs = []
    for sweep in sweeps:
        if sweep not in SWEEP_CONFIGS:
            continue
        csv_path = os.path.join(outdir, f"acb_summary_{sweep}.csv")
        if not os.path.exists(csv_path):
            continue
        x_col, x_label = SWEEP_CONFIGS[sweep]
        df = pd.read_csv(csv_path)

        # timeseries label for highest-load point
        if sweep == "ut":
            ts_label = f"ut{df.ut_count.max()}"
        elif sweep == "interval":
            ts_label = f"iv{df.interval_ms.min()}"
        else:
            ts_label = f"ps{df.pkt_size.max()}"

        ts_path = os.path.join(outdir, f"ts_{ts_label}_dynamic_p.csv")
        ts = pd.read_csv(ts_path) if os.path.exists(ts_path) else None
        row_configs.append((sweep, df, x_col, x_label, ts, ts_label))

    if not row_configs:
        print("[WARN] No data found for combined plot.")
        return

    nrows = len(row_configs)
    fig, axes = plt.subplots(nrows, 3, figsize=(3.5 * 3, FIG_H * nrows))
    if nrows == 1:
        axes = [axes]

    for row_idx, (sweep, df, x_col, x_label, ts, ts_label) in enumerate(row_configs):
        ax_col, ax_thr, ax_ts = axes[row_idx]

        # Col 0: collision rate
        for mode in MODES:
            sub = df[df.acb_mode == mode].sort_values(x_col)
            ax_col.plot(sub[x_col], sub.collision_rate,
                        color=COLORS[mode], marker=MARKERS[mode], label=LABELS[mode])
        ax_col.set_xlabel(x_label)
        ax_col.set_ylabel("Collision Rate")
        ax_col.set_ylim(bottom=0)
        ax_col.yaxis.set_major_formatter(mticker.FormatStrFormatter("%.2f"))
        ax_col.legend(fontsize=7, loc="upper left")
        ax_col.grid(linestyle="--", linewidth=0.5, alpha=0.6)
        ax_col.set_axisbelow(True)

        # Col 1: throughput
        for mode in MODES:
            sub = df[df.acb_mode == mode].sort_values(x_col)
            ax_thr.plot(sub[x_col], sub.successes,
                        color=COLORS[mode], marker=MARKERS[mode], label=LABELS[mode])
        ax_thr.set_xlabel(x_label)
        ax_thr.set_ylabel("Successful Accesses")
        ax_thr.set_ylim(bottom=0)
        ax_thr.legend(fontsize=7, loc="upper left")
        ax_thr.grid(linestyle="--", linewidth=0.5, alpha=0.6)
        ax_thr.set_axisbelow(True)

        # Col 2: ACB convergence timeseries
        if ts is not None:
            ax2 = ax_ts.twinx()
            ax_ts.plot(ts.time_s, ts.acb_factor,     color=COLORS["dynamic_p"], label="ACB factor $p$")
            ax2.plot(ts.time_s,   ts.collision_rate,  color=COLORS["none"],      label="Collision rate", linestyle="--")
            ax_ts.set_xlabel("Time (s)")
            ax_ts.set_ylabel("ACB Factor $p$", color=COLORS["dynamic_p"])
            ax2.set_ylabel("Collision Rate",    color=COLORS["none"])
            ax_ts.tick_params(axis="y", labelcolor=COLORS["dynamic_p"])
            ax2.tick_params(axis="y", labelcolor=COLORS["none"])
            ax_ts.set_ylim(0, 1.19)
            ax2.set_ylim(0, 0.49)
            lines1, lab1 = ax_ts.get_legend_handles_labels()
            lines2, lab2 = ax2.get_legend_handles_labels()
            ax_ts.legend(lines1 + lines2, lab1 + lab2, fontsize=7, loc="upper center", ncol=2)
            ax_ts.grid(linestyle="--", linewidth=0.5, alpha=0.5)
            # ax_ts.set_title(f"Dynamic ACB convergence ({ts_label})", fontsize=8)
        else:
            ax_ts.set_visible(False)

    fig.tight_layout()
    out = os.path.join(figdir, "fig_combined.pdf")
    fig.savefig(out, bbox_inches="tight")
    fig.savefig(out.replace(".pdf", ".png"), bbox_inches="tight")
    plt.close(fig)
    print(f"Saved {out}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sweep",  default="ut",
                        help="Sweep variable: ut / interval / pktsize / all")
    parser.add_argument("--outdir", default="results")
    parser.add_argument("--figdir", default="results")
    args = parser.parse_args()

    os.makedirs(args.figdir, exist_ok=True)

    sweeps = list(SWEEP_CONFIGS.keys()) if args.sweep == "all" else [args.sweep]
    for s in sweeps:
        run_sweep(s, args.outdir, args.figdir)

    plot_combined(args.outdir, args.figdir, sweeps)

    print("\nDone.")


if __name__ == "__main__":
    main()
