# TransportationAnalysis

A benchmark comparing three ways of sending small messages over an impaired network:

| Protocol | Setup | Reliability | Reply timeout |
|---|---|---|---|
| **TCP** | Kernel three-way handshake | Handled by the kernel | None set by the program |
| **Custom RUDP** | Two-way handshake (SYN, SYN-ACK) | Checksums, sequence numbers, ACKs, up to 15 attempts | 1 s, fixed |
| **Raw UDP** | None | None (no retries) | 500 ms |

Each client sends 200 messages of 128 bytes over loopback, one at a time, waiting for a reply (or a timeout) before sending the next. Linux `tc netem` adds delay, loss and reordering, and `tcpdump` records the traffic.

## Results

![Benchmark comparison](benchmark_comparison.png)

- **Clean network:** all three perform about the same.
- **Reliability:** TCP and RUDP delivered every message in all four profiles.
- **Tail latency:** under loss, RUDP's p99 round-trip time is about 1 s, matching its fixed retransmission timeout. TCP's stays far lower.
- **Goodput:** RUDP trails TCP in every impaired profile, most visibly in `wifi_light`.

These figures come from one run. Loss and jitter are random, so your numbers will differ. Read [Limitations](#limitations) before comparing UDP with the others.

## Network profiles

The rules apply to the loopback interface, so they affect both directions and the round-trip delay is about twice the value shown.

| Profile | `netem` settings |
|---|---|
| `clean` | `delay 10ms` |
| `wifi_light` | `delay 25ms 5ms loss 2%` |
| `mobile_lossy` | `delay 60ms 15ms distribution normal loss 8% 25%` |
| `congested_burst` | `delay 100ms 20ms loss 15% 50% reorder 2% 50%` |

## Getting started

### Requirements

- Linux with `sudo` access and `netem` support in the kernel
- `gcc`, `tc` (from `iproute2`) and `tcpdump`
- Python 3 with `numpy`, `pandas` and `matplotlib`

On Debian or Ubuntu:

```bash
sudo apt install build-essential iproute2 tcpdump python3-numpy python3-pandas python3-matplotlib
```

### Build

```bash
git clone https://github.com/BigOlPotat/TransportationAnalysis.git
cd TransportationAnalysis/MetricDataProtocol

for p in tcp rudp udp; do
  gcc -O2 -o ${p}_server ${p}_server.c
  gcc -O2 -o ${p}_client ${p}_client.c
done
```

### Run

By default every profile runs 5 times, which can take around 15 to 45 minutes. For a quicker check, use `sudo RUNS=1 bash run_benchmarks.sh`. 

```bash
sudo bash run_benchmarks.sh
python3 analyze_results.py
```

> **Warning:** the script replaces the root queueing discipline on `lo` and removes it on exit. While it runs, all local traffic on your machine is delayed and dropped too. Port 8080 must be free.

## Output

Everything is written to `MetricDataProtocol/results/`:

| File | Contents |
|---|---|
| `<protocol>_<profile>.csv` | One row per message; `seq` 0 is the handshake |
| `pcap_<protocol>_<profile>.pcap` | Packet capture |
| `benchmark_summary.csv` | Handshake time, delivery, goodput, p50/p99/max RTT, packet count, wire overhead |
| `benchmark_comparison.png` | Four-panel chart |

## Project layout

```
.
├── benchmark_comparison.png   # Sample results
└── MetricDataProtocol/
    ├── bench.h                # Shared settings, packet format, checksum
    ├── tcp_client.c / tcp_server.c
    ├── rudp_client.c / rudp_server.c
    ├── udp_client.c / udp_server.c
    ├── run_benchmarks.sh      # Applies profiles and runs all tests
    └── analyze_results.py     # Builds the summary table and chart
```

Message count, payload size, port, RUDP timeout and retry limit are set in `bench.h`. Rebuild after changing them. If you change the port, update `run_benchmarks.sh` too.

## Limitations

- **Timeouts differ between protocols.** RUDP waits a fixed 1 s, while TCP adapts its timeout to the measured round-trip time.
- **Wire overhead likely omits dropped packets.** `netem` discards them before `tcpdump` sees them.
- **One message in flight at a time.** Goodput reflects latency and recovery time, not maximum throughput.
- **Loopback only.** Client addresses are fixed to `127.0.0.1`.

## Troubleshooting

If wire packet counts are 0, check that the `.pcap` files exist. On some distributions `tcpdump` drops root privileges and cannot write to `results/`; adding `-Z root` to the `tcpdump` command in `run_benchmarks.sh` fixes that.
