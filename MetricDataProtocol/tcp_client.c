#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "bench.h"

static int recv_exact(int fd, void *buf, size_t len) {
    size_t total = 0;
    char *p = (char *)buf;
    while (total < len) {
        ssize_t n = recv(fd, p + total, len - total, 0);
        if (n <= 0) return -1;
        total += (size_t)n;
    }
    return 0;
}

int main(int argc, char *argv[]) {
    const char *csv_path = (argc > 1) ? argv[1] : "tcp_results.csv";
    FILE *csv = open_csv(csv_path);
    if (!csv) exit(EXIT_FAILURE);

    int sock_fd = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in serv_addr;
    memset(&serv_addr, 0, sizeof(serv_addr));
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);

    // Log 3-way handshake duration as seq = 0 (bytes_payload = 0)
    uint64_t hs_start = now_ns();
    if (connect(sock_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("TCP connect failed");
        exit(EXIT_FAILURE);
    }
    uint64_t hs_end = now_ns();
    fprintf(csv, "tcp,0,%llu,%llu,%.4f,0,1,0\n",
            (unsigned long long)hs_start, (unsigned long long)hs_end,
            (hs_end - hs_start) / 1e6);

    char payload[PAYLOAD_SIZE];
    for (uint32_t i = 1; i <= NUM_MESSAGES; i++) {
        memset(payload, 'A' + (i % 26), PAYLOAD_SIZE);

        uint64_t t_send = now_ns();
        send(sock_fd, payload, PAYLOAD_SIZE, 0);

        uint32_t net_ack = 0;
        int ok = (recv_exact(sock_fd, &net_ack, sizeof(net_ack)) == 0);
        uint64_t t_ack = now_ns();

        double rtt_ms = (t_ack - t_send) / 1e6;
        // Note: kernel handles TCP retries internally (logged as 0 in user-space; measured via pcap)
        fprintf(csv, "tcp,%u,%llu,%llu,%.4f,0,%d,%d\n",
                i, (unsigned long long)t_send, (unsigned long long)t_ack,
                rtt_ms, ok ? 1 : 0, ok ? PAYLOAD_SIZE : 0);
    }

    fclose(csv);
    close(sock_fd);
    return 0;
}