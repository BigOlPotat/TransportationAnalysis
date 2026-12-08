/*
*udp_server.c
*
*Author: Thomas Lebak
*Date: 2026-12-07
*Class: ECE 258
*Instructor: Professor Mints
*
*Purpose: This source file contains the main function for the UDP server, which receives messages from a UDP client and logs performance metrics.
*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "bench.h"

int main(void) {
    
    // Create a UDP socket, bind to the specified port, and listen for incoming messages
    int sock_fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_len = sizeof(client_addr);

    // Set up the UDP server address structure
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    // Bind the socket to the address and port, then listen for incoming messages
    if (bind(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("UDP bind failed");
        exit(EXIT_FAILURE);
    }
    
    char buf[PAYLOAD_SIZE];
    // Continuously receive messages and echo back the sequence number for RTT measurement
    while (1) {
        ssize_t n = recvfrom(sock_fd, buf, sizeof(buf), 0,
                             (struct sockaddr *)&client_addr, &addr_len);
        if (n <= 0) continue;

        // Echo sequence header (first 4 bytes) back so client measures arrival & RTT
        if (n >= (ssize_t)sizeof(uint32_t)) {
            uint32_t seq_net;
            memcpy(&seq_net, buf, sizeof(uint32_t));
            if (ntohl(seq_net) == 0xFFFFFFFF) break; // Sentinel to stop server cleanly
            sendto(sock_fd, &seq_net, sizeof(seq_net), 0,
                   (struct sockaddr *)&client_addr, addr_len);
        }
    }

    close(sock_fd);
    return 0;
}