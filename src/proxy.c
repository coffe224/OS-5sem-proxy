#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include <ctype.h>
#include <stdbool.h>

#include "parser.h"

#define BUFFER_SIZE 8192
#define MAX_HEADERS 32

// DNS-резолвинг
int resolve_hostname(const char *hostname, struct sockaddr_in *addr) {
    struct addrinfo hints = {0};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *res;

    if (getaddrinfo(hostname, NULL, &hints, &res) != 0) {
        perror("getaddrinfo error");
        return -1;
    }

    if (res == NULL) return -1;

    struct sockaddr_in *ipv4 = (struct sockaddr_in *)res->ai_addr;
    addr->sin_family = AF_INET;
    addr->sin_addr = ipv4->sin_addr;

    freeaddrinfo(res);
    return 0;
}

void *handle_client(void *arg) {
    int client_fd = *(int *)arg;
    free(arg);

    char buffer[BUFFER_SIZE];
    ssize_t received = 0;
    ssize_t total_received = 0;

    // читаем HTTP-запрос до пустой строки
    while (1) {
        received = read(client_fd, buffer + total_received, BUFFER_SIZE - total_received - 1);
        if (received < 0) {
            perror("Error reading from client");
            close(client_fd);
            return NULL;
        }
        if (received == 0) {
            printf("Client closed connection prematurely.\n");
            close(client_fd);
            return NULL;
        }
        total_received += received;
        buffer[total_received] = '\0';

        if (strstr(buffer, "\r\n\r\n")) break;

        if (total_received >= BUFFER_SIZE - 1) {
            fprintf(stderr, "Request too large\n");
            close(client_fd);
            return NULL;
        }
    }

    // Разбор первой строки
    char method[16], url[1024], version[16];
    printf("%s", buffer);
    if (sscanf(buffer, "%15s %1023s %15s", method, url, version) != 3) {
        fprintf(stderr, "Invalid request line\n");
        close(client_fd);
        return NULL;
    }

    if (strncmp(version, "HTTP/1.", 7) != 0) {
        fprintf(stderr, "Only HTTP/1.x is supported\n");
        close(client_fd);
        return NULL;
    }

    if (strcmp(method, "GET") != 0) {
        fprintf(stderr, "Only GET method is supported\n");
        close(client_fd);
        return NULL;
    }

    // парсим заголовки
    header_t headers[MAX_HEADERS];
    int headers_end_pos = 0;
    int headers_count = parse_headers(strchr(buffer, '\n') + 1, 
                                      headers, MAX_HEADERS, &headers_end_pos);
    if (headers_count < 0) {
        fprintf(stderr, "Failed to parse headers\n");
        close(client_fd);
        return NULL;
    }

    // находим заголовок Host
    const char *host_header = find_header(headers, headers_count, "Host");
    if (!host_header) {
        fprintf(stderr, "Host header missing\n");
        close(client_fd);
        return NULL;
    }

    // адрес сервера
    struct sockaddr_in server_addr = {0};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(80);

    // проверяем Host как IP-адрес, иначе DNS-резолвинг
    if (inet_pton(AF_INET, host_header, &server_addr.sin_addr) <= 0) {
        if (resolve_hostname(host_header, &server_addr) != 0) {
            fprintf(stderr, "Could not resolve hostname: %s\n", host_header);
            close(client_fd);
            return NULL;
        }
    }

    // Создаём сокет для подключения к целевому серверу
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket error");
        close(client_fd);
        return NULL;
    }

    // Устанавливаем соединение с целевым сервером
    if (connect(server_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("connect error");
        close(client_fd);
        close(server_fd);
        return NULL;
    }

    // пересылаем HTTP-запрос на сервер
    ssize_t sent = 0;
    ssize_t to_send = total_received;
    while (sent < to_send) {
        ssize_t n = write(server_fd, buffer + sent, to_send - sent);
        if (n <= 0) {
            perror("write to server error");
            close(client_fd);
            close(server_fd);
            return NULL;
        }
        sent += n;
    }

    // читаем ответ от сервера и пересылаем клиенту
    while ((received = read(server_fd, buffer, BUFFER_SIZE)) > 0) {
        ssize_t written = 0;
        while (written < received) {
            ssize_t n = write(client_fd, buffer + written, received - written);
            if (n <= 0) {
                perror("Error writing to client");
                close(client_fd);
                close(server_fd);
                return NULL;
            }
            written += n;
        }
    }

    if (received < 0) {
        perror("Error reading from server");
    }

    // успешное завершение
    printf("Connection with client closed.\n");
    close(client_fd);
    close(server_fd);

    return NULL;
}

bool check_port(const char *port_str) {
    if (!port_str || !*port_str)
        return false;

    for (const char *p = port_str; *p; p++) {
        if (!isdigit((unsigned char)*p))
            return false;
    }

    long port = strtol(port_str, NULL, 10);
    if (port < 1 || port > 65535)
        return false;

    return true;
}


int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <port>\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (!check_port(argv[1])) {
        fprintf(stderr, "Invalid port: %s\n", argv[1]);
        return EXIT_FAILURE;
    }

    int port = atoi(argv[1]);

    int listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket error");
        return EXIT_FAILURE;
    }

    int opt = 1;
    if (setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        perror("setsockopt error");
        close(listen_fd);
        return EXIT_FAILURE;
    }

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind error");
        close(listen_fd);
        return EXIT_FAILURE;
    }

    if (listen(listen_fd, 128) < 0) {
        perror("listen error");
        close(listen_fd);
        return EXIT_FAILURE;
    }

    printf("HTTP/1.0 proxy listening on port %d\n", port);

    // на каждого клиента создаём detached поток
    while (1) {
        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int *client_fd = malloc(sizeof(int));
        if (client_fd == NULL) {
            fprintf(stderr, "Failed malloc\n");
            continue;
        }
        *client_fd = accept(listen_fd, (struct sockaddr *)&client_addr, &client_len);
        if (*client_fd < 0) {
            perror("accept error");
            free(client_fd);
            continue;
        }

        pthread_t tid;
        pthread_attr_t attr;
        pthread_attr_init(&attr);
        pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);

        if (pthread_create(&tid, &attr, handle_client, client_fd) != 0) {
            perror("pthread_create error");
            close(*client_fd);
            free(client_fd);
        }
        pthread_attr_destroy(&attr);
    }

    close(listen_fd);
    return EXIT_SUCCESS;
}