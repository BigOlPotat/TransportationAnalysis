#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include "bench.h"

static int send_reliable(int sock_fd, struct sockaddr_in *server_addr, socklen_t addr_len,
                         uint32_t seq, uint8_t flags, const char *data, uint16_t data_len,
                         uint64_t *out_send_ns, uint64_t *out_ack_ns, int *out_retries) {
    reliable_pkt_t pkt;
    memset(&pkt, 0, sizeof(pkt));
    pkt.seq_num = seq;
    pkt.flags = flags;
    pkt.payload_len = data_len;
    if (data && data_len > 0) memcpy(pkt.payload, data, data_len);

    uint16_t csum = compute_checksum(&pkt);
    pkt.seq_num = htonl(seq);
    pkt.payload_len = htons(data_len);
    pkt.checksum = htons(csum);

    size_t send_size = sizeof(reliable_pkt_t) - PAYLOAD_SIZE + data_len;
    *out_send_ns = now_ns();
    *out_retries = 0;

    for (int attempt = 1; attempt <= MAX_RETRIES; attempt++) {
        sendto(sock_fd, &pkt, send_size, 0, (struct sockaddr *)server_addr, addr_len);

        reliable_pkt_t ack_pkt;
        memset(&ack_pkt, 0, sizeof(ack_pkt));
        ssize_t n = recvfrom(sock_fd, &ack_pkt, sizeof(ack_pkt), 0, NULL, NULL);

        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                (*out_retries)++;
                continue;
            }
            return -1;
        }

        uint32_t recv_ack_num = ntohl(ack_pkt.ack_num);
        uint16_t recv_csum = ntohs(ack_pkt.checksum);

        reliable_pkt_t check_ack = ack_pkt;
        check_ack.seq_num = ntohl(ack_pkt.seq_num);
        check_ack.ack_num = recv_ack_num;
        check_ack.payload_len = ntohs(ack_pkt.payload_len);
        check_ack.checksum = 0;

        if (recv_csum != compute_checksum(&check_ack)) {
            (*out_retries)++;
            continue;
        }

        if ((ack_pkt.flags & FLAG_ACK) && recv_ack_num == seq + 1) {
            *out_ack_ns = now_ns();
            return 0;
        }
    }
    *out_ack_ns = now_ns();
    return -1;
}

int main(int argc, char *argv[]) {
    const char *csv_path = (argc > 1) ? argv[1] : "rudp_results.csv";
    FILE *csv = open_csv(csv_path);
    if (!csv) exit(EXIT_FAILURE);

    int sock_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct timeval tv = { .tv_sec = TIMEOUT_SEC, .tv_usec = TIMEOUT_USEC };
    setsockopt(sock_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    struct sockaddr_in server_addr;
    socklen_t addr_len = sizeof(server_addr);
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &server_addr.sin_addr);

    uint32_t current_seq = 100;
    uint64_t t_send = 0, t_ack = 0;
    int retries = 0;

    // 1. Handshake (logged as seq = 0)
    int hs_ok = (send_reliable(sock_fd, &server_addr, addr_len, current_seq, FLAG_SYN,
                               NULL, 0, &t_send, &t_ack, &retries) == 0);
    fprintf(csv, "rudp,0,%llu,%llu,%.4f,%d,%d,0\n",
            (unsigned long long)t_send, (unsigned long long)t_ack,
            (t_ack - t_send) / 1e6, retries, hs_ok ? 1 : 0);
    if (!hs_ok) {
        fclose(csv);
        close(sock_fd);
        exit(EXIT_FAILURE);
    }
    current_seq++;

    // 2. Data Packets (seq = 1..NUM_MESSAGES)
    char payload[PAYLOAD_SIZE];
    for (uint32_t i = 1; i <= NUM_MESSAGES; i++) {
        memset(payload, 'A' + (i % 26), PAYLOAD_SIZE);
        int ok = (send_reliable(sock_fd, &server_addr, addr_len, current_seq, FLAG_DAT,
                                payload, PAYLOAD_SIZE, &t_send, &t_ack, &retries) == 0);
        fprintf(csv, "rudp,%u,%llu,%llu,%.4f,%d,%d,%d\n",
                i, (unsigned long long)t_send, (unsigned long long)t_ack,
                (t_ack - t_send) / 1e6, retries, ok ? 1 : 0, ok ? PAYLOAD_SIZE : 0);
        current_seq++;
    }

    // 3. Teardown
    send_reliable(sock_fd, &server_addr, addr_len, current_seq, FLAG_FIN,
                  NULL, 0, &t_send, &t_ack, &retries);

    fclose(csv);
    close(sock_fd);
    return 0;
}