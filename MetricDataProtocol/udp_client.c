/*
*udp_client.c
*
*Author: Thomas Lebak
*Date: 2026-12-07
*Class: ECE 258
*Instructor: Professor Mints
*
*Purpose: This source file contains the main function for the UDP client, which sends messages to a UDP server and logs performance metrics.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include "bench.h"

// Main function for the UDP client
int main(int argc, char *argv[]) {
    // Determine CSV output path from command-line argument or default
    const char *csv_path = (argc > 1) ? argv[1] : "udp_results.csv";
    FILE *csv = open_csv(csv_path);
    if (!csv) exit(EXIT_FAILURE);

    int sock_fd = socket(AF_INET, SOCK_DGRAM, 0);

    // 100ms timeout just to wait for echo response (no retries performed)
    struct timeval tv = { .tv_sec = 0, .tv_usec = 500000 };
    setsockopt(sock_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    // Set up server address structure
    struct sockaddr_in server_addr;
    socklen_t addr_len = sizeof(server_addr);
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);

    // Log 0ms handshake for schema parity
    uint64_t t0 = now_ns();
    fprintf(csv, "udp,0,%llu,%llu,0.0000,0,1,0\n",
            (unsigned long long)t0, (unsigned long long)t0);

    // Send NUM_MESSAGES messages and log RTTs
    char payload[PAYLOAD_SIZE];
    for (uint32_t i = 1; i <= NUM_MESSAGES; i++) {
        memset(payload, 'A' + (i % 26), PAYLOAD_SIZE);
        uint32_t seq_net = htonl(i);
        memcpy(payload, &seq_net, sizeof(uint32_t));

        uint64_t t_send = now_ns();
        sendto(sock_fd, payload, PAYLOAD_SIZE, 0,
               (struct sockaddr *)&server_addr, addr_len);

        uint32_t ack_seq_net = 0;
        int delivered = 0;
        ssize_t n = recvfrom(sock_fd, &ack_seq_net, sizeof(ack_seq_net), 0, NULL, NULL);
        uint64_t t_ack = now_ns();

        // Drain any late-arriving delayed echo from an earlier packet
        while (n == sizeof(uint32_t) && ntohl(ack_seq_net) < i) {
            n = recvfrom(sock_fd, &ack_seq_net, sizeof(ack_seq_net), 0, NULL, NULL);
            t_ack = now_ns();
        }
        if (n == sizeof(uint32_t) && ntohl(ack_seq_net) == i) {
            delivered = 1;
        }

        double rtt_ms = delivered ? ((t_ack - t_send) / 1e6) : -1.0;
        fprintf(csv, "udp,%u,%llu,%llu,%.4f,0,%d,%d\n",
                i, (unsigned long long)t_send, (unsigned long long)t_ack,
                rtt_ms, delivered, delivered ? PAYLOAD_SIZE : 0);
    }

    // Send stop sentinel to server
    uint32_t stop_sig = htonl(0xFFFFFFFF);
    sendto(sock_fd, &stop_sig, sizeof(stop_sig), 0,
           (struct sockaddr *)&server_addr, addr_len);

    fclose(csv);
    close(sock_fd);
    return 0;
}