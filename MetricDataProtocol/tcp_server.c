/*
*tcp_server.c
*
*Author: Thomas Lebak
*Date: 2026-12-07
*Class: ECE 258
*Instructor: Professor Mints
*
*Purpose: This source file contains the main function for the TCP server, which receives messages from a TCP client and logs performance metrics.
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include "bench.h"

// Receives exactly 'len' bytes from the socket, handling partial reads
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

// Main function for the TCP server
int main(void) {
    
    // Create a TCP socket, bind to the specified port, and listen for incoming connections
    int server_fd, client_fd;
    struct sockaddr_in addr;
    socklen_t addr_len = sizeof(addr);
    char buf[PAYLOAD_SIZE];

    // Set up the TCP server socket
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    // Bind to the specified port and listen for incoming connections
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    // Bind the socket to the address and port, then listen for incoming connections
    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("TCP bind failed");
        exit(EXIT_FAILURE);
    }
    listen(server_fd, 5);

    client_fd = accept(server_fd, (struct sockaddr *)&addr, &addr_len);
    if (client_fd < 0) {
        perror("TCP accept failed");
        exit(EXIT_FAILURE);
    }

    for (uint32_t i = 0; i < NUM_MESSAGES; i++) {
        if (recv_exact(client_fd, buf, PAYLOAD_SIZE) < 0) break;
        uint32_t net_ack = htonl(i + 1);
        send(client_fd, &net_ack, sizeof(net_ack), 0);
    }

    close(client_fd);
    close(server_fd);
    return 0;
}