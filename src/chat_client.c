/*
 * chat_client.c
 *
 * created on: 2025-03-27
 *     author: deepaks
 *
 * copyright (C) 2025 Deepak Shanmugam
 *
 * compile:
 * gcc -o client.out chat_client.c
 *
 * run:
 * ./client <ip_address> <port_number>
 *
 * Ex: ./client.out 127.0.0.1 8080
 */

#include <stdio.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <arpa/inet.h>

#define BUFFER_LEN 1024

int
main(int argc, char *argv[])
{
    char buffer[BUFFER_LEN];
    struct sockaddr_in server_addr;
    uint16_t server_port;
    int server_fd, activity, recv_bytes;
    fd_set master_fds, read_fds;
    /* check proper arguments */
    if (argc != 3) {
        fprintf(stderr, "missing argument!\n");
        return 1;
    }
    /* convert port string to 16 bit unsigned int (unsigned short) */
    if (sscanf(argv[2], "%" SCNu16 "", &server_port) != 1) {
        fprintf(stderr, "port converstion failed!\n");
        return 1;
    }
    /* create socket */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket error");
        return 1;
    }
    /* give server details */
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(server_port);
    if (inet_pton(AF_INET, argv[1], &server_addr.sin_addr) == 0) {
        perror("inet_pton error");
        close(server_fd);
        return 1;
    }
    fprintf(stdout, "connecting...\n");
    /* connect to the server */
    if (connect(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) != 0) {
        perror("connect error");
        close(server_fd);
        return 1;
    }
    fprintf(stdout, "successfully connected to %s:%" PRIu16 "\n", argv[1], server_port);
    /* set the fds */
    FD_ZERO(&master_fds);
    FD_SET(0, &master_fds);
    FD_SET(server_fd, &master_fds);
    /* start loop */
    while (1) {
        read_fds = master_fds;
        /* wait for the activity */
        activity = select(server_fd + 1, &read_fds, NULL, NULL, NULL);
        if (activity <= 0) {
            perror("select error");
            break;
        }
        /* if an activity in stdin */
        if (FD_ISSET(0, &read_fds)) {
            if (fgets(buffer, BUFFER_LEN - 1, stdin) == NULL) {
                fprintf(stderr, "EOF reached in stdin!\n");
                break;
            }
            if (send(server_fd, buffer, BUFFER_LEN - 1, 0) <= 0) {
                perror("send error");
                break;
            }
            continue;
        }
        /* if an activity in server_fd */
        if (FD_ISSET(server_fd, &read_fds)) {
            recv_bytes = recv(server_fd, buffer, BUFFER_LEN - 1, 0);
            if (recv_bytes <= 0) {
                perror("recv error");
                break;
            }
            buffer[recv_bytes] = '\0';
            fprintf(stdout, "> %s", buffer);
            continue;
        }
    }
    /* clost the server_fd */
    close(server_fd);
    return 0;
}
