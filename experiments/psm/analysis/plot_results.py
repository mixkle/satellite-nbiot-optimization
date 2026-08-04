#!/usr/bin/env python3
"""
Plot results for NB-IoT PSM MIDA optimization simulation.
Generates 3 publication-quality figures (PNG + PDF).
"""

import os
import glob
import argparse
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

# Original publication style
plt.rcParams.update({
    'font.family': 'Arial',
    'font.size': 12,
    'axes.labelsize': 12,
    'axes.titlesize': 12,
    'xtick.labelsize': 12,
    'ytick.labelsize': 14,
    'legend.fontsize': 10,
    'figure.dpi': 150,
    'lines.linewidth': 1.5,
    'axes.grid': False,
    'grid.alpha': 0.3,
    'axes.spines.top': True,
    'axes.spines.right': True,
})

BAR_ORDER = ['aggressive', 'moderate', 'mida', 'conservative', 'oracle']

LABELS = {
    'mida':         'MIDA (Proposed)',
    'conservative': 'Static Conservative',
    'aggressive':   'Static Aggressive',
    'oracle':       'Ideal Oracle',
    'moderate':     'Static Moderate',
}
COLORS = {
    'mida':         '#2196F3',
    'conservative': '#FF9800',
    'aggressive':   '#F44336',
    'oracle':       '#4CAF50',
    'moderate':     '#9C27B0',
}
HATCHES = {
    'mida':         '',
    'conservative': '//',
    'aggressive':   'xx',
    'oracle':       '..',
    'moderate':     '\\\\',
}
STATIC_T3324 = {
    'conservative': 120,
    'moderate':      16,
    'aggressive':     8,
}
STATIC_LINESTYLE = {
    'conservative': '-.',
    'moderate':     (0, (3, 1, 1, 1)),
    'aggressive':   ':',
}


def load_summaries(output_dir):
    data = {s: {'ddr': [], 'energy': []} for s in BAR_ORDER}
    for strat in BAR_ORDER:
        for f in glob.glob(os.path.join(output_dir, f"{strat}_seed*_summary.csv")):
            df = pd.read_csv(f)
            if len(df) > 0:
                data[strat]['ddr'].append(float(df['ddr'].iloc[0]))
                data[strat]['energy'].append(float(df['avg_energy_J'].iloc[0]))
    return data


def load_t3324_seed1(output_dir):
    t3324_data = {}
    for strat in ['mida', 'oracle']:
        files = glob.glob(os.path.join(output_dir, f"{strat}_seed1_t3324.csv"))
        if files:
            t3324_data[strat] = pd.read_csv(files[0])
    return t3324_data


def plot_ddr(data, output_dir):
    fig, ax = plt.subplots(figsize=(5, 3))

    x = np.arange(len(BAR_ORDER))
    width = 0.55

    for i, strat in enumerate(BAR_ORDER):
        vals = data[strat]['ddr'] or [0.0]
        mean = np.mean(vals) * 100
        err  = np.std(vals)  * 100 if len(vals) > 1 else 0
        ax.bar(i, mean, width,
            #    color=COLORS[strat], hatch=HATCHES[strat],
               color=COLORS[strat],
               hatch=HATCHES[strat],
               edgecolor='black', linewidth=0.8,
               label=LABELS[strat], yerr=err,
               capsize=0, error_kw={'linewidth': 0})
        ax.text(i, mean + err + 1.5, f'{mean:.1f}%',
                ha='center', va='bottom', fontsize=12, fontweight='bold')

    ax.set_xticks(x)
    ax.set_xticklabels([LABELS[s] for s in BAR_ORDER], rotation=15, fontsize=12)  # ha='right'
    ax.set_ylabel('Downlink Delivery Ratio (%)', fontsize=13)
    # ax.set_title('Downlink Paging Delivery Ratio Comparison')
    ax.set_ylim(0, 115)
    # ax.yaxis.set_major_formatter(ticker.FormatStrFormatter('%g%%'))
    # ax.legend(loc='upper left', framealpha=0.9, fontsize=9.6)
    ax.yaxis.grid(True, linestyle='--', which='major', color='grey', alpha=.25)

    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(os.path.join(output_dir, f'fig1_ddr.{ext}'),
                    dpi=300, bbox_inches='tight')
    plt.close(fig)
    print("Saved fig1_ddr.png/pdf")


def plot_energy(data, output_dir):
    fig, ax = plt.subplots(figsize=(5, 3))

    x = np.arange(len(BAR_ORDER))
    width = 0.55

    for i, strat in enumerate(BAR_ORDER):
        vals = data[strat]['energy'] or [0.0]
        mean = np.mean(vals)
        err  = np.std(vals) if len(vals) > 1 else 0
        ax.bar(i, mean, width,
               color=COLORS[strat],
               hatch=HATCHES[strat],
               edgecolor='black', linewidth=0.8,
               label=LABELS[strat], yerr=err,
               capsize=0, error_kw={'linewidth': 0})
        ax.text(i, mean + err + 5, f'{mean:.0f}J',
                ha='center', va='bottom', fontsize=12, fontweight='bold')

    ax.set_xticks(x)
    ax.set_xticklabels([LABELS[s] for s in BAR_ORDER], rotation=15, fontsize=12)    # ha='right'
    ax.set_ylabel('Energy Consumption (J)', fontsize=13)
    ax.set_ylim(0,3300)
    # ax.set_title('Energy Consumption Comparison (6-hour simulation)')
    # ax.legend(loc='upper left', framealpha=0.9)
    ax.yaxis.grid(True, linestyle='--', which='major', color='grey', alpha=.25)

    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(os.path.join(output_dir, f'fig2_energy.{ext}'),
                    dpi=300, bbox_inches='tight')
    plt.close(fig)
    print("Saved fig2_energy.png/pdf")


def plot_t3324_evolution(t3324_data, output_dir):
    fig, ax = plt.subplots(figsize=(5, 3))

    # Static reference lines
    for strat, yval in STATIC_T3324.items():
        ax.axhline(y=yval, color=COLORS[strat],
                   linestyle=STATIC_LINESTYLE[strat],
                   linewidth=1.2, alpha=0.7,
                   label=f"{LABELS[strat]} ({yval}s)")

    # MIDA — seed 1, single UE (ue=0)
    if 'mida' in t3324_data and len(t3324_data['mida']) > 0:
        df  = t3324_data['mida']
        ue0 = df[df['ue'] == 0].sort_values('time_s')
        x_h = ue0['time_s'].astype(float).values / 3600
        mu  = ue0['t3324_s'].astype(float).values
        ax.plot(x_h, mu, color=COLORS['mida'], linewidth=1.5,
                label=f"{LABELS['mida']}")

    # Oracle — seed 1, single UE (ue=0)
    if 'oracle' in t3324_data and len(t3324_data['oracle']) > 0:
        df  = t3324_data['oracle']
        ue0 = df[df['ue'] == 0].sort_values('time_s')
        x_h = ue0['time_s'].astype(float).values / 3600
        mu  = ue0['t3324_s'].astype(float).values
        ax.plot(x_h, mu, color=COLORS['oracle'], linewidth=1, linestyle='--',    
                label=f"{LABELS['oracle']} (D_total+0.1s)")

    ax.set_xlabel('Simulation Time (hours)', fontsize=14)
    ax.set_ylabel('T3324 Value (s)', fontsize=14)
    # ax.set_title('T3324 Parameter Evolution Over Time (UE 0, Seed 1)')
    ax.legend(loc='upper right', framealpha=0.9, fontsize=7)
    ax.set_xlim(left=0)
    ax.set_ylim(bottom=0)

    fig.tight_layout()
    for ext in ('png', 'pdf'):
        fig.savefig(os.path.join(output_dir, f'fig3_t3324_evolution.{ext}'),
                    dpi=300, bbox_inches='tight')
    plt.close(fig)
    print("Saved fig3_t3324_evolution.png/pdf")


def main():
    parser = argparse.ArgumentParser(description='Plot PSM MIDA simulation results')
    parser.add_argument('--output-dir', default='results/generated', help='Results directory')
    args = parser.parse_args()

    output_dir = args.output_dir
    os.makedirs(output_dir, exist_ok=True)

    print(f"Loading results from {output_dir}/")
    data       = load_summaries(output_dir)
    t3324_data = load_t3324_seed1(output_dir)

    plot_ddr(data, output_dir)
    plot_energy(data, output_dir)
    plot_t3324_evolution(t3324_data, output_dir)

    print(f"\nAll figures saved to {output_dir}/")


if __name__ == '__main__':
    main()
