#
#analyze_results.py
#
#Author: Thomas Lebak
#Date: 2026-12-07
#Class: ECE 258
#Instructor: Professor Mints
#
#Purpose: Analyze benchmark results from UDP, TCP, and RUDP tests
#

import os
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

OUT_DIR = "results"
MASTER_CSV = os.path.join(OUT_DIR, "all_trials.csv")
PROFILES = ["clean", "wifi_light", "mobile_lossy", "congested_burst"]
PROTOCOLS = ["tcp", "rudp", "udp"]
PROTO_LABELS = {"tcp": "TCP (Kernel)", "rudp": "Custom RUDP (2-Way)", "udp": "Raw UDP"}

def main():
    if not os.path.exists(MASTER_CSV):
        print(f"Missing {MASTER_CSV}. Run 'sudo ./run_benchmarks.sh' first.")
        return

    raw_df = pd.read_csv(MASTER_CSV)
    raw_df["Protocol"] = raw_df["proto_key"].map(PROTO_LABELS)

    # Compute Mean and Standard Deviation across the 5 trials
    grouped = raw_df.groupby(["profile", "proto_key", "Protocol"], as_index=False).agg(
        delivery_mean=("delivery_pct", "mean"), delivery_std=("delivery_pct", "std"),
        goodput_mean=("goodput_kbps", "mean"), goodput_std=("goodput_kbps", "std"),
        p99_mean=("p99_ms", "mean"), p99_std=("p99_ms", "std"),
        overhead_mean=("overhead_ratio", "mean"), overhead_std=("overhead_ratio", "std"),
    ).fillna(0)

    # Save clean summary table for your report
    summary_path = os.path.join(OUT_DIR, "benchmark_summary_multitrial.csv")
    grouped.drop(columns=["proto_key"]).round(2).to_csv(summary_path, index=False)
    print("\n=== MULTI-TRIAL BENCHMARK SUMMARY (MEAN ± SD) ===")
    print(grouped.drop(columns=["proto_key"]).round(2).to_string(index=False))

    # Plot 2x2 Comparison Dashboard with Error Bars
    fig, axes = plt.subplots(2, 2, figsize=(14, 10))
    fig.suptitle("Transport Protocol Performance (Mean ± SD Across 5 Trials)", fontsize=14, fontweight="bold")

    x = np.arange(len(PROFILES))
    width = 0.25
    colors = {"tcp": "#2b5c8f", "rudp": "#d95f02", "udp": "#1b9e77"}

    metrics = [
        ("delivery", "Delivery Completeness (%)", axes[0, 0], False),
        ("goodput", "Effective Goodput (KB/s)", axes[0, 1], False),
        ("p99", "Tail Latency — p99 RTT (ms, Log Scale)", axes[1, 0], True),
        ("overhead", "Wire Bandwidth Amplification (Wire Bytes / Payload)", axes[1, 1], False),
    ]

    for prefix, title, ax, use_log in metrics:
        for idx, proto in enumerate(PROTOCOLS):
            sub = grouped[grouped["proto_key"] == proto].set_index("profile").reindex(PROFILES)
            means = sub[f"{prefix}_mean"].values
            stds = sub[f"{prefix}_std"].values
            # Prevent lower error bars from dropping <= 0 on a logarithmic axis
            yerr = [np.minimum(stds, means * 0.9), stds] if use_log else stds

            ax.bar(
                x + (idx - 1) * width, means, width,
                yerr=yerr, capsize=3, error_kw={"elinewidth": 1.2, "ecolor": "#333333"},
                label=PROTO_LABELS[proto], color=colors[proto]
            )

        ax.set_title(title, fontweight="bold")
        ax.set_xticks(x)
        ax.set_xticklabels(PROFILES)
        if use_log:
            ax.set_yscale("log")
        ax.grid(axis="y", linestyle="--", alpha=0.5)
        ax.legend()

    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plot_path = os.path.join(OUT_DIR, "benchmark_comparison_multitrial.png")
    plt.savefig(plot_path, dpi=150)
    print(f"\nSaved summary table to '{summary_path}' and plot to '{plot_path}'.")

if __name__ == "__main__":
    main()