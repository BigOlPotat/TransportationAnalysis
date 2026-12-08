#
#run_benchmarks.sh
#
#Author: Thomas Lebak
#Date: 2026-12-07
#Class: ECE 258
#Instructor: Professor Mints
#
#Purpose: This script runs benchmarks for TCP, UDP, and RUDP protocols under various network conditions.
#

#!/bin/bash
IFACE="lo"
PORT=8080
OUT_DIR="results"
TRIALS=5
MASTER_CSV="$OUT_DIR/all_trials.csv"
mkdir -p "$OUT_DIR"

echo "trial,profile,proto_key,delivery_pct,goodput_kbps,p99_ms,overhead_ratio" > "$MASTER_CSV"

PROFILES=(
  "clean|delay 10ms"
  "wifi_light|delay 25ms 5ms loss 2%"
  "mobile_lossy|delay 60ms 15ms distribution normal loss 8% 25%"
  "congested_burst|delay 100ms 20ms loss 15% 50% reorder 2% 50%"
)

trap "sudo tc qdisc del dev $IFACE root 2>/dev/null; sudo chown -R ${SUDO_USER:-$USER}:${SUDO_USER:-$USER} $OUT_DIR 2>/dev/null" EXIT

for entry in "${PROFILES[@]}"; do
  NAME="${entry%%|*}"
  NETEM_ARGS="${entry##*|}"
  echo "=== Profile: $NAME ($NETEM_ARGS) ==="

  sudo tc qdisc del dev $IFACE root 2>/dev/null
  sudo tc qdisc add dev $IFACE root netem $NETEM_ARGS

  for ((t=1; t<=TRIALS; t++)); do
    echo "  -- Trial $t / $TRIALS --"
    for PROTO in tcp rudp udp; do
      PCAP="$OUT_DIR/pcap_${PROTO}_${NAME}.pcap"
      CSV="$OUT_DIR/${PROTO}_${NAME}.csv"

      sudo tcpdump -i $IFACE -nn "port $PORT" -w "$PCAP" 2>/dev/null &
      CAP_PID=$!
      sleep 0.2

      ./${PROTO}_server > /dev/null &
      SRV_PID=$!
      sleep 0.2

      ./${PROTO}_client "$CSV"

      kill $SRV_PID 2>/dev/null
      sudo kill -2 $CAP_PID 2>/dev/null
      sleep 0.2

      # Extract metrics from this trial into master CSV, then overwrite files next trial
      python3 -c "
import struct, numpy as np, pandas as pd
df = pd.read_csv('$CSV')
d = df[df['seq'] > 0]
ok = d[d['delivered'] == 1]
deliv = len(ok)/len(d)*100 if len(d) else 0
pbytes = int(ok['bytes_payload'].sum())
dur = max((d['ack_ts_ns'].max() - d['send_ts_ns'].min())/1e9, 1e-6)
gp = (pbytes/1024.0)/dur
p99 = float(np.percentile(ok['rtt_ms'], 99)) if not ok.empty else 0
wbytes = 0
with open('$PCAP', 'rb') as f:
    hdr = f.read(24)
    endian = '<' if struct.unpack('<I', hdr[:4])[0] in (0xA1B2C3D4, 0xA1B23C4D) else '>'
    while True:
        ph = f.read(16)
        if len(ph) < 16: break
        _, _, il, ol = struct.unpack(endian + 'IIII', ph)
        f.seek(il, 1)
        wbytes += ol
ov = wbytes/pbytes if pbytes > 0 else 0
with open('$MASTER_CSV', 'a') as out:
    out.write(f'$t,$NAME,$PROTO,{deliv:.4f},{gp:.4f},{p99:.4f},{ov:.4f}\n')
"
    done
  done
done