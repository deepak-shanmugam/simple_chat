/*
 * chat_server.c
 *
 * created on: 2025-03-25
 *     author: deepaks
 *
 * copyright (C) 2025 Deepak Shanmugam
 *
 * compile:
 * gcc -o server.out chat_server.c
 *
 * run:
 * ./server.out
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <arpa/inet.h>

#define BUFFER_LEN 1024
#define IP_LEN 150
#define MAX_CLIENT 32
#define LISTEN_QUEUE 16
#define SERVER_PORT 3636
#define SERVER_IPV4_ADDR "0.0.0.0"

struct connection_storage {
    struct sockaddr_in addr;
    socklen_t len;
    int fd;
};

/* static functions */
static int init_server();
static int clear_server();
static int set_server_socket();
static int get_available_connection_index();
static int send_message_to_client(char *msg, int src_index);
static int send_message(char *msg, int dest_fd);
static void handle_signal(int sig);

/* global static variables */
static struct connection_storage connection[MAX_CLIENT] = {0};
static fd_set master_fds, read_fds;
static char buffer[BUFFER_LEN];
static char ip[IP_LEN];
static FILE *log = NULL;

int
main(int argc, char *argv[])
{
    int client_fd, max_fd;
    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);
    int client_index, activity, bytes;
    /* initialize signal handling */
    signal(SIGINT, handle_signal);
    /* initialize the server data */
    if (init_server() != 0) {
        printf("init error!\n");
        return 1;
    }
    /* start and set the server socket */
    if (set_server_socket() < 0) {
        printf("socket creation failed!\n");
        clear_server();
        return 1;
    }
    fprintf(log, "Listening...\n");
    /* prepare the fd_set */
    FD_ZERO(&master_fds);
    FD_SET(connection[0].fd, &master_fds);
    max_fd = connection[0].fd;
    /* start functioning in a loop */
    while (1) {
        /* block the execution using select till some activity arises */
        read_fds = master_fds;
        activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);
        if (activity <= 0) {
            perror("select error");
            continue;
        }
        /* navigate to each connection connection_storage */
        for (int index = 0; index < MAX_CLIENT; index++) {
            if (connection[index].fd < 0) {
                continue;
            }
            if (FD_ISSET(connection[index].fd, &read_fds) == 0) {
                continue;
            }
            /* when the activity is from server_fd */
            if (index == 0) {
                /* accept the new connection */
                client_fd = accept(connection[index].fd, (struct sockaddr *)&client_addr, &client_len);
                if (client_fd < 0) {
                    perror("accept error");
                    continue;
                }
                /* store the ip address of new connection */
                if (inet_ntop(AF_INET, &client_addr.sin_addr, ip, IP_LEN) <= 0) {
                    perror("inet_ntop error (new connection)");
                    close(client_fd);
                    continue;
                }
                client_index = get_available_connection_index();
                /* when maximum client already present */
                if (client_index >= MAX_CLIENT) {
                    /* generate message content */
                    strcpy(buffer, "ignoring connection, due to maximum client capacity\n");
                    /* send message to the new client */
                    send_message(buffer, client_fd);
                    /* generate new message content */
                    strcpy(buffer, "new connection ignored: ");
                    strcat(buffer, ip);
                    strcat(buffer, ", due to maximum connection.\n");
                    /* store the info in log and stdout */
                    fprintf(log, "%s", buffer);
                    fprintf(stdout, "%s", buffer);
                    /* close the connection to new client */
                    close(client_fd);
                    continue;
                }
                /* add the new client to the connection */
                connection[client_index].addr = client_addr;
                connection[client_index].len = sizeof(client_addr);
                connection[client_index].fd = client_fd;
                /* add new client to the fd_set */
                FD_SET(client_fd, &master_fds);
                if (client_fd > max_fd) {
                    max_fd = client_fd;
                }
                /* generate message content */
                strcpy(buffer, "new connection joined: ");
                strcat(buffer, ip);
                strcat(buffer, "\n");
                /* send message to client, stdout and log */
                fprintf(log, "%s", buffer);
                fprintf(stdout, "%s", buffer);
                send_message_to_client(buffer, index);
                continue;
            }
            /* if new message received from the client */
            bytes = recv(connection[index].fd, buffer, BUFFER_LEN - 1, 0);
            /* get the ip address of the current client from connection_storage */
            inet_ntop(AF_INET, &connection[index].addr.sin_addr, ip, IP_LEN);
            /* when client closes the connection or receive error occurred */
            if (bytes <= 0) {
                if (bytes < 0) {
                    perror("recv error");
                }
                /* remove the client from the fd_set and close the connection */
                FD_CLR(connection[index].fd, &master_fds);
                close(connection[index].fd);
                connection[index].fd = -1;
                /* generate message content */
                strcpy(buffer, "disconnected client: ");
                strcat(buffer, ip);
                strcat(buffer, "\n");
                /* log the message and also send the message to all clients */
                fprintf(log, "%s", buffer);
                fprintf(stdout, "%s", buffer);
                send_message_to_client(buffer, index);
                continue;
            }
            /* send the received message to all the other clients */
            buffer[bytes] = '\0';
            send_message_to_client(buffer, index);
            continue;
        }
    }
    /* close the connection */
    clear_server();
    return 0;
}

static int
init_server()
{
    log = fopen("server_log.txt", "a");
    if (log == NULL) {
        return 1;
    }
    for (int index = 0; index < MAX_CLIENT; index++) {
        connection[index].len = sizeof(connection[index].addr);
        connection[index].fd = -1;
    }
    return 0;
}

static int
clear_server()
{
    for (int index = MAX_CLIENT - 1; index >= 0; index--) {
        if (connection[index].fd < 0) {
            continue;
        }
        close(connection[index].fd);
        connection[index].fd = -1;
    }
    fclose(log);
    log = NULL;
    return 0;
}

static int
set_server_socket()
{
    int server_fd;
    struct sockaddr_in server_addr;
    /* create socket */
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket error");
        return -1;
    }
    /* setup the server info */
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;
    /* bind the socket */
    if (bind(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) != 0) {
        perror("bind error");
        close(server_fd);
        return -1;
    }
    /* listen throught the socket */
    if (listen(server_fd, LISTEN_QUEUE) != 0) {
        perror("listen error");
        close(server_fd);
        return -1;
    }
    printf("Listening...\n");
    /* store the sever information in the 0th index of connection */
    connection[0].addr = server_addr;
    connection[0].len = sizeof(server_addr);
    connection[0].fd = server_fd;
    return server_fd;
}

static int
get_available_connection_index()
{
    for (int index = 0; index < MAX_CLIENT; index++) {
        if (connection[index].fd < 0) {
            return index;
        }
    }
    return MAX_CLIENT;
}

static int
send_message_to_client(char *msg, int src_index)
{
    if (msg == NULL) {
        return -1;
    }
    for (int index = 0; index < MAX_CLIENT; index++) {
        if (index == 0 || index == src_index || connection[index].fd < 0) {
            continue;
        }
        send_message(msg, connection[index].fd);
    }
    return 0;
}

static int
send_message(char *msg, int dest_fd)
{
    int bytes;
    if (msg == NULL) {
        return -2;
    }
    bytes = send(dest_fd, msg, strlen(msg), 0);
    if (bytes < 0) {
        perror("send error");
        return -1;
    }
    if (bytes == 0) {
        printf("send bytes is 0\n");
    }
    return bytes;
}

static void
handle_signal(int sig)
{
    printf("\nshutting down the server...\n");
    clear_server();
    exit(0);
}
