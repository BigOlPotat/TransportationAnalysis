#!/bin/bash
IFACE="lo"
PORT=8080
OUT_DIR="results"
mkdir -p "$OUT_DIR"

PROFILES=(
  "clean|delay 10ms"
  "wifi_light|delay 25ms 5ms loss 2%"
  "mobile_lossy|delay 60ms 15ms distribution normal loss 8% 25%"
  "congested_burst|delay 100ms 20ms loss 15% 50% reorder 2% 50%"
)

# Ensure clean tc state and normal file ownership on exit
trap "sudo tc qdisc del dev $IFACE root 2>/dev/null; sudo chown -R ${SUDO_USER:-$USER}:${SUDO_USER:-$USER} $OUT_DIR 2>/dev/null" EXIT

for entry in "${PROFILES[@]}"; do
  NAME="${entry%%|*}"
  NETEM_ARGS="${entry##*|}"
  echo "=== Running Profile: $NAME ($NETEM_ARGS) ==="

  sudo tc qdisc del dev $IFACE root 2>/dev/null
  sudo tc qdisc add dev $IFACE root netem $NETEM_ARGS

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
  done
done