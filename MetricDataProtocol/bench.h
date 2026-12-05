#ifndef BENCH_H
#define BENCH_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <time.h>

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