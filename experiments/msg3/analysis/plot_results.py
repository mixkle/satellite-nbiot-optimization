#!/usr/bin/env python3
"""
Plot MSG3 repetition optimization results for GEO satellite NB-IoT.
12 scenarios = 3 ECL levels × 4 MSG3 strategies.
Generates publication-quality figures for the paper.
"""

import argparse
import pandas as pd
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import numpy as np
import os

parser = argparse.ArgumentParser(description='Plot MSG3 simulation results')
parser.add_argument('--input-dir', default='results/generated')
parser.add_argument('--output-dir', default='results/generated')
args = parser.parse_args()
os.makedirs(args.output_dir, exist_ok=True)

# ---- Configuration ----
ecl_levels = [0, 1, 2]
# ecl_labels = ['ECL-0\n(Good Channel\nCL=139 dB)', 'ECL-1\n(Medium Channel\nCL=149 dB)', 'ECL-2\n(Poor Channel\nCL=159 dB)']
ecl_labels = ['ECL-0\n(Good Channel)', 'ECL-1\n(Medium Channel)', 'ECL-2\n(Poor Channel)']
# ecl_labels = ['ECL-0', 'ECL-1', 'ECL-2']
strategies = ['r4', 'r32', 'r128', 'adaptive']
# strategy_labels = ['Fixed r4', 'Fixed r32', 'Fixed r128', 'Adaptive\n(Proposed)']
strategy_labels = ['r4', 'r32', 'r128', 'Adaptive (Proposed)']
colors = ['#4878CF', '#6ACC65', '#D65F5F', '#B47CC7']
hatches = ['', '///', '\\\\\\', 'xxx']

# ---- Load data ----
data = {}
for ecl in ecl_levels:
    for strat in strategies:
        fname = os.path.join(args.input_dir, f'msg3_results_ecl{ecl}_{strat}.csv')
        if os.path.exists(fname):
            data[(ecl, strat)] = pd.read_csv(fname)
        else:
            print(f"Warning: {fname} not found")

if not data:
    print("No data files found. Run the simulation first.")
    exit(1)

# ---- IEEE-style plot settings ----
plt.rcParams.update({
    'font.size': 14,    # 9
    'font.family': 'Arial',
    'axes.labelsize': 14,    #8
    'axes.titlesize': 14,    #8
    'xtick.labelsize': 16,   #8
    'ytick.labelsize': 16,   #8
    'legend.fontsize': 14,   #8
    'figure.dpi': 300,
    'savefig.bbox': 'tight',
    'lines.linewidth': 1.5,
    'axes.grid': False,
    'grid.alpha': 0.3,
})

x_ecl = np.arange(len(ecl_levels))
width = 0.2
fig_width = 5     # 4.5
fig_height = 3    # 2.5

# ---- Fig 1: Average RACH energy per ECL × strategy ----
fig, ax = plt.subplots(figsize=(fig_width, fig_height))
for i, (strat, label, color, hatch) in enumerate(zip(strategies, strategy_labels, colors, hatches)):
    energies = []
    stds = []
    for ecl in ecl_levels:
        if (ecl, strat) in data:
            e = data[(ecl, strat)]['rachEnergy_mJ']
            energies.append(e.mean())
            stds.append(e.std())
        else:
            energies.append(0); stds.append(0)
    offset = (i - 1.5) * width
    bars = ax.bar(x_ecl + offset, energies, # yerr=stds, capsize=3,
                  width=width, label=label.replace('\n', ' '),
                  color=color, edgecolor='black', linewidth=0.7, hatch=hatch)   # hatch=hatch
    for bar, val in zip(bars, energies):
        if val > 0:
            ax.text(bar.get_x() + bar.get_width()/2, bar.get_height() + max(stds)*0.1,
                    f'{val:.1f}', ha='center', va='bottom', fontsize=8, fontweight='bold')

ax.set_xticks(x_ecl)
ax.set_xticklabels(ecl_labels, fontsize=10)
ax.set_ylabel('Average RACH Energy (mJ)')
ax.set_ylim(0, 132)
ax.yaxis.grid(True, linestyle='--', which='major', color='grey', alpha=.25)
# ax.set_title('(a) Average RACH Energy per UE by ECL Level')
ax.legend(loc='lower center', bbox_to_anchor=(0.5, 1),
          fontsize=10, ncol=4)
plt.tight_layout()
plt.savefig(os.path.join(args.output_dir, 'fig1_energy_comparison.png'))
plt.savefig(os.path.join(args.output_dir, 'fig1_energy_comparison.pdf'), dpi=300)
plt.close()
print("Saved fig1_energy_comparison.pdf")

# ---- Fig 2: RACH success rate per ECL × strategy ----
fig, ax = plt.subplots(figsize=(fig_width, fig_height))
for i, (strat, label, color, hatch) in enumerate(zip(strategies, strategy_labels, colors, hatches)):
    rates = []
    for ecl in ecl_levels:
        if (ecl, strat) in data:
            sr = data[(ecl, strat)]['rachSuccess'].mean() * 100
            rates.append(sr)
        else:
            rates.append(0)
    offset = (i - 1.5) * width
    bars = ax.bar(x_ecl + offset, rates, width=width, label=label.replace('\n', ' '),
                  color=color, edgecolor='black', linewidth=0.7, hatch=hatch)   # hatch=hatch
    for bar, val in zip(bars, rates):
        if val > 0:
            ax.text(bar.get_x() + bar.get_width()/2, bar.get_height() + 1,
                    f'{val:.0f}%', ha='center', va='bottom', fontsize=8, fontweight='bold')

ax.set_xticks(x_ecl)
ax.set_xticklabels(ecl_labels, fontsize=10)
ax.set_ylabel('RACH Success Rate (%)')
# ax.set_title('(b) RACH Success Rate by ECL Level')
ax.set_ylim(0, 110)
ax.yaxis.grid(True, linestyle='--', which='major', color='grey', alpha=.25)
# ax.legend(loc='lower left', fontsize=8, ncol=2)
ax.legend(loc='lower center', bbox_to_anchor=(0.5, 1),
          fontsize=10, ncol=4)
plt.tight_layout()
plt.savefig(os.path.join(args.output_dir, 'fig2_success_rate.png'))
plt.savefig(os.path.join(args.output_dir, 'fig2_success_rate.pdf'))
plt.close()
print("Saved fig2_success_rate.pdf")

# ---- Fig 3: Energy CDF for ECL2 (most interesting case) ----
# fig, ax = plt.subplots(figsize=(5, 3.5))
# for strat, label, color in zip(strategies, strategy_labels, colors):
#     if (2, strat) in data:
#         e = np.sort(data[(2, strat)]['rachEnergy_mJ'].values)
#         cdf = np.arange(1, len(e)+1) / len(e)
#         ax.plot(e, cdf, label=label.replace('\n', ' '), color=color, linewidth=1.5)
# ax.set_xlabel('Energy Consumption (mJ)')
# ax.set_ylabel('CDF')
# ax.set_title('(c) CDF of RACH Energy — ECL-2 (Poor Channel)')
# ax.legend(loc='lower right', fontsize=8)
# plt.tight_layout()
# plt.savefig('fig3_energy_cdf.pdf')
# plt.close()
# print("Saved fig3_energy_cdf.pdf")

# ---- Fig 4: Assigned repetitions per ECL × strategy ----
fig, ax = plt.subplots(figsize=(fig_width, fig_height))
for i, (strat, label, color, hatch) in enumerate(zip(strategies, strategy_labels, colors, hatches)):
    reps = []
    for ecl in ecl_levels:
        if (ecl, strat) in data:
            r = data[(ecl, strat)]['assignedReps'].mean()
            reps.append(r)
        else:
            reps.append(0)
    offset = (i - 1.5) * width
    bars = ax.bar(x_ecl + offset, reps, width=width, label=label.replace('\n', ' '),
                  color=color, edgecolor='black', linewidth=0.7, hatch=hatch)  # hatch=hatch
    for bar, val in zip(bars, reps):
        if val > 0:
            ax.text(bar.get_x() + bar.get_width()/2, bar.get_height() + 0.3,
                    f'{val:.0f}', ha='center', va='bottom', fontsize=8, fontweight='bold')

ax.set_xticks(x_ecl)
ax.set_xticklabels(ecl_labels, fontsize=10)
ax.set_ylabel('Average MSG3 Repetitions')
ax.set_ylim(0, 145)
# ax.set_title('(c) Average Assigned MSG3 Repetitions by ECL Level')
ax.yaxis.grid(True, linestyle='--', which='major', color='grey', alpha=.25)
# ax.legend(loc='upper left', fontsize=8, ncol=2)
ax.legend(loc='lower center', bbox_to_anchor=(0.5, 1),
          fontsize=10, ncol=4)
plt.tight_layout()
plt.savefig(os.path.join(args.output_dir, 'fig3_msg3_reps.png'), dpi=300)
plt.savefig(os.path.join(args.output_dir, 'fig3_msg3_reps.pdf'), dpi=300)
plt.close()
print("Saved fig3_msg3_reps.pdf")

# ---- Fig 5: Energy savings of adaptive vs r128 (per ECL) ----
# fig, ax = plt.subplots(figsize=(5, 3.5))
# savings_vs_r128 = []
# for ecl in ecl_levels:
#     if (ecl, 'r128') in data and (ecl, 'adaptive') in data:
#         e_r128 = data[(ecl, 'r128')]['rachEnergy_mJ'].mean()
#         e_adap = data[(ecl, 'adaptive')]['rachEnergy_mJ'].mean()
#         savings_vs_r128.append((e_r128 - e_adap) / e_r128 * 100)
#     else:
#         savings_vs_r128.append(0)

# bar_colors = ['#4878CF' if s >= 0 else '#D65F5F' for s in savings_vs_r128]
# bars = ax.bar(x_ecl, savings_vs_r128, color=bar_colors, edgecolor='black', linewidth=0.8, width=0.5)
# ax.axhline(y=0, color='black', linewidth=0.8)
# ax.set_xticks(x_ecl)
# ax.set_xticklabels(ecl_labels, fontsize=9)
# ax.set_ylabel('Energy Savings vs Fixed r128 (%)')
# ax.set_title('(e) Energy Savings: Adaptive vs Fixed r128')
# for bar, val in zip(bars, savings_vs_r128):
#     ypos = bar.get_height() + 0.5 if val >= 0 else bar.get_height() - 2.0
#     ax.text(bar.get_x() + bar.get_width()/2, ypos,
#             f'{val:.1f}%', ha='center', va='bottom', fontsize=9)
# plt.tight_layout()
# plt.savefig('fig5_energy_savings.pdf')
# plt.close()
# print("Saved fig5_energy_savings.pdf")

# ---- Print summary table ----
# print("\n=== Summary Table ===")
# print(f"{'ECL':<6} {'Strategy':<12} {'Avg Energy (mJ)':<18} {'Std Dev':<12} {'Success Rate':<15} {'Avg Reps':<10}")
# print("-" * 75)
# for ecl in ecl_levels:
#     for strat in strategies:
#         if (ecl, strat) in data:
#             df = data[(ecl, strat)]
#             print(f"ECL{ecl}   {strat:<12} {df['rachEnergy_mJ'].mean():<18.2f} "
#                   f"{df['rachEnergy_mJ'].std():<12.2f} "
#                   f"{df['rachSuccess'].mean()*100:<15.1f}% "
#                   f"{df['assignedReps'].mean():<10.1f}")

# print("\nAll figures saved.")
