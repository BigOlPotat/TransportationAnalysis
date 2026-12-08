/*
bench.h

Author: Thomas Lebak
Date: 2026-12-07
Class: ECE 258

Purpose: 
        This header file defines constants, structures, and utility functions for benchmarking TCP, UDP, and RUDP protocols. 
         It includes definitions for packet structures, checksum computation, and CSV logging for performance metrics.

Usage:
        Make sure you are in the correct directory, then use the below command to compile all client and server files:

            for p in tcp rudp udp; do
                gcc -O2 -Wall -Wextra ${p}_server.c -o${p}_server
                gcc -O2 -Wall -Wextra ${p}_client.c -o${p}_client
            done

        Next, run the automated benchmark script to execute the clients and servers under different network conditions:

            chmod +x run_benchmarks.sh
            ./run_benchmarks.sh

        Finally, analyze the results with the provided Python script:

            pip install pandas matplotlib
            python3 analyze_results.py

        Outputs are saved to results/benchmark_summary.csv and results/benchmark_comparison.png
*/


#ifndef BENCH_H
#define BENCH_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>

// Benchmarking constants
#define PORT 8080
#define NUM_MESSAGES 200
#define PAYLOAD_SIZE 128
#define TIMEOUT_SEC 1
#define TIMEOUT_USEC 0
#define MAX_RETRIES 15

// RUDP Control Flags
#define FLAG_SYN 0x01
#define FLAG_ACK 0x02
#define FLAG_DAT 0x04
#define FLAG_FIN 0x08

// Reliable Packet Structure for RUDP
typedef struct __attribute__((packed)) {
    uint32_t seq_num;
    uint32_t ack_num;
    uint8_t  flags;
    uint16_t payload_len;
    uint16_t checksum;
    char     payload[PAYLOAD_SIZE];
} reliable_pkt_t;

// High-resolution monotonic timestamp in nanoseconds
static inline uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
}

// 16-bit one's complement Internet Checksum
static inline uint16_t compute_checksum(const reliable_pkt_t *pkt) {
    reliable_pkt_t temp = *pkt;
    temp.checksum = 0;

    const uint16_t *ptr = (const uint16_t *)&temp;
    size_t len = sizeof(reliable_pkt_t) - PAYLOAD_SIZE + temp.payload_len;
    uint32_t sum = 0;

    while (len > 1) {
        sum += *ptr++;
        len -= 2;
    }
    if (len == 1) {
        sum += *(const uint8_t *)ptr;
    }
    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    return (uint16_t)(~sum);
}

// Writes standardized CSV header
static inline FILE *open_csv(const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        perror("fopen CSV failed");
        return NULL;
    }
    fprintf(fp, "protocol,seq,send_ts_ns,ack_ts_ns,rtt_ms,retries,delivered,bytes_payload\n");
    return fp;
}

#endif