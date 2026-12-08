/*
*rudp_server.c
*
*Author: Thomas Lebak
*Date: 2026-12-07
*Class: ECE 258
*Instructor: Professor Mints
*
*Purpose: This C program implements a reliable UDP (RUDP) server that benchmarks the performance of a custom RUDP protocol.
*         It receives a series of messages from a client, sends acknowledgments, and handles connection establishment and teardown. 
*         The server logs the results to a CSV file for analysis.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "bench.h"

// Computes the checksum for a reliable packet, treating the checksum field as zero during calculation
static void send_ack(int sock_fd, struct sockaddr_in *client_addr, socklen_t addr_len,
                     uint32_t ack_num, uint8_t extra_flags) {
    reliable_pkt_t ack_pkt;
    memset(&ack_pkt, 0, sizeof(ack_pkt));
    ack_pkt.ack_num = ack_num;                  // Host byte order first
    ack_pkt.flags = FLAG_ACK | extra_flags;
    ack_pkt.payload_len = 0;

    uint16_t csum = compute_checksum(&ack_pkt); // Compute checksum before htonl()
    ack_pkt.ack_num = htonl(ack_num);           // Now convert to network byte order
    ack_pkt.checksum = htons(csum);

    size_t pkt_size = sizeof(reliable_pkt_t) - PAYLOAD_SIZE;
    sendto(sock_fd, &ack_pkt, pkt_size, 0, (struct sockaddr *)client_addr, addr_len);
}

// Main function for the RUDP server
int main(void) {
    
    // Create a UDP socket, bind to the specified port, and listen for incoming messages
    int sock_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_len = sizeof(client_addr);

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("RUDP bind failed");
        exit(EXIT_FAILURE);
    }

    uint32_t expected_seq = 0;
    int connected = 0;

    // Continuously receive packets, handle connection establishment, data transfer, and teardown
    while (1) {
        reliable_pkt_t recv_pkt;
        memset(&recv_pkt, 0, sizeof(recv_pkt));
        ssize_t n = recvfrom(sock_fd, &recv_pkt, sizeof(recv_pkt), 0,
                             (struct sockaddr *)&client_addr, &addr_len);
        if (n <= 0) continue;

        uint32_t seq = ntohl(recv_pkt.seq_num);
        uint16_t payload_len = ntohs(recv_pkt.payload_len);
        uint16_t received_csum = ntohs(recv_pkt.checksum);

        reliable_pkt_t check_pkt = recv_pkt;
        check_pkt.seq_num = seq;
        check_pkt.ack_num = ntohl(recv_pkt.ack_num);
        check_pkt.payload_len = payload_len;
        check_pkt.checksum = 0;

        if (received_csum != compute_checksum(&check_pkt)) continue;

        if (recv_pkt.flags & FLAG_SYN) {
            expected_seq = seq + 1;
            connected = 1;
            send_ack(sock_fd, &client_addr, addr_len, expected_seq, FLAG_SYN);
            continue;
        }
        if (!connected) continue;

        if (recv_pkt.flags & FLAG_FIN) {
            send_ack(sock_fd, &client_addr, addr_len, seq + 1, FLAG_FIN);
            break; // Exit cleanly after benchmark session completes
        }

        if (recv_pkt.flags & FLAG_DAT) {
            if (seq == expected_seq) {
                expected_seq++;
                send_ack(sock_fd, &client_addr, addr_len, expected_seq, 0);
            } else if (seq < expected_seq) {
                send_ack(sock_fd, &client_addr, addr_len, expected_seq, 0);
            }
        }
    }

    close(sock_fd);
    return 0;
}