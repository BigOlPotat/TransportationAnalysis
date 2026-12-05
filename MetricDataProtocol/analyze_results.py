import os
import struct
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

OUT_DIR = "results"
PROFILES = ["clean", "wifi_light", "mobile_lossy", "congested_burst"]
PROTOCOLS = ["tcp", "rudp", "udp"]
PROTO_LABELS = {"tcp": "TCP (Kernel)", "rudp": "Custom RUDP (2-Way)", "udp": "Raw UDP"}

def get_pcap_stats(pcap_path):
    """Parses a standard libpcap file without external dependencies to count packets and wire bytes."""
    if not os.path.exists(pcap_path):
        return 0, 0
    total_packets = 0
    total_wire_bytes = 0
    with open(pcap_path, "rb") as f:
        global_hdr = f.read(24)
        if len(global_hdr) < 24:
            return 0, 0
        magic = struct.unpack("<I", global_hdr[:4])[0]
        endian = "<" if magic in (0xA1B2C3D4, 0xA1B23C4D) else ">"

        while True:
            pkt_hdr = f.read(16)
            if len(pkt_hdr) < 16:
                break
            _, _, incl_len, orig_len = struct.unpack(endian + "IIII", pkt_hdr)
            f.seek(incl_len, os.SEEK_CUR)
            total_packets += 1
            total_wire_bytes += orig_len
    return total_packets, total_wire_bytes

def main():
    records = []

    for profile in PROFILES:
        for proto in PROTOCOLS:
            csv_file = os.path.join(OUT_DIR, f"{proto}_{profile}.csv")
            pcap_file = os.path.join(OUT_DIR, f"pcap_{proto}_{profile}.pcap")

            if not os.path.exists(csv_file):
                print(f"[WARN] Missing {csv_file}, skipping...")
                continue

            df = pd.read_csv(csv_file)
            hs_row = df[df["seq"] == 0]
            data_df = df[df["seq"] > 0]

            hs_ms = float(hs_row["rtt_ms"].iloc[0]) if not hs_row.empty else 0.0
            delivered_df = data_df[data_df["delivered"] == 1]

            total_msgs = len(data_df)
            delivered_msgs = len(delivered_df)
            delivery_pct = (delivered_msgs / total_msgs * 100.0) if total_msgs > 0 else 0.0
            payload_bytes = int(delivered_df["bytes_payload"].sum())

            # Total transfer duration from first send to last ack/timeout
            t_start = data_df["send_ts_ns"].min()
            t_end = data_df["ack_ts_ns"].max()
            duration_s = max((t_end - t_start) / 1e9, 1e-6)
            goodput_kbps = (payload_bytes / 1024.0) / duration_s

            # Latency percentiles (only on delivered messages)
            if not delivered_df.empty:
                p50_ms = float(np.percentile(delivered_df["rtt_ms"], 50))
                p99_ms = float(np.percentile(delivered_df["rtt_ms"], 99))
                max_stall_ms = float(delivered_df["rtt_ms"].max())
            else:
                p50_ms = p99_ms = max_stall_ms = 0.0

            app_retries = int(data_df["retries"].sum())
            wire_pkts, wire_bytes = get_pcap_stats(pcap_file)
            overhead_ratio = (wire_bytes / payload_bytes) if payload_bytes > 0 else 0.0

            records.append({
                "Profile": profile,
                "Protocol": PROTO_LABELS[proto],
                "proto_key": proto,
                "Handshake (ms)": round(hs_ms, 2),
                "Delivery (%)": round(delivery_pct, 1),
                "Goodput (KB/s)": round(goodput_kbps, 2),
                "p50 RTT (ms)": round(p50_ms, 2),
                "p99 RTT (ms)": round(p99_ms, 2),
                "Max Stall (ms)": round(max_stall_ms, 2),
                "Wire Pkts": wire_pkts,
                "Wire Overhead (x)": round(overhead_ratio, 2),
            })

    summary = pd.DataFrame(records)
    if summary.empty:
        print("No benchmark CSV files found. Run 'sudo ./run_benchmarks.sh' first.")
        return

    # Save aggregated summary table
    summary.drop(columns=["proto_key"]).to_csv(os.path.join(OUT_DIR, "benchmark_summary.csv"), index=False)
    print("\n=== TRANSPORT PROTOCOL BENCHMARK SUMMARY ===")
    print(summary.drop(columns=["proto_key"]).to_string(index=False))

    # Generate 2x2 Comparison Dashboard
    fig, axes = plt.subplots(2, 2, figsize=(14, 10))
    fig.suptitle("Transport Protocol Performance Under tc netem Impairments", fontsize=14, fontweight="bold")

    x = np.arange(len(PROFILES))
    width = 0.25
    colors = {"tcp": "#2b5c8f", "rudp": "#d95f02", "udp": "#1b9e77"}

    metrics = [
        ("Delivery (%)", "Delivery Completeness (%)", axes[0, 0], False),
        ("Goodput (KB/s)", "Effective Goodput (KB/s)", axes[0, 1], False),
        ("p99 RTT (ms)", "Tail Latency — p99 RTT (ms, Log Scale)", axes[1, 0], True),
        ("Wire Overhead (x)", "Wire Bandwidth Amplification (Wire Bytes / Payload)", axes[1, 1], False),
    ]

    for col, title, ax, use_log in metrics:
        for idx, proto in enumerate(PROTOCOLS):
            sub = summary[summary["proto_key"] == proto].set_index("Profile").reindex(PROFILES)
            vals = sub[col].fillna(0).values
            ax.bar(x + (idx - 1) * width, vals, width, label=PROTO_LABELS[proto], color=colors[proto])

        ax.set_title(title, fontweight="bold")
        ax.set_xticks(x)
        ax.set_xticklabels(PROFILES)
        if use_log:
            ax.set_yscale("log")
        ax.grid(axis="y", linestyle="--", alpha=0.5)
        ax.legend()

    plt.tight_layout(rect=[0, 0, 1, 0.96])
    plt.savefig(os.path.join(OUT_DIR, "benchmark_comparison.png"), dpi=150)
    print("\nSaved table to 'benchmark_summary.csv' and charts to 'benchmark_comparison.png'.")

if __name__ == "__main__":
    main()