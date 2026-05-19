#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>
#include <getopt.h>
#include "config.h"

typedef struct {
    int fd;
    char buffer[BUFFER_SIZE];
    int length;
} ClientState;

static long long ServerStateValue = 0;
static ClientState Clients[MAX_CLIENTS];
static struct pollfd PollFds[MAX_CLIENTS + 1];

void ParseServerArgs(int argc, char *argv[], AppConfig *config) {
    int opt;
    strcpy(config->configPath, DEFAULT_CONFIG_PATH);
    while ((opt = getopt(argc, argv, "c:")) != -1) {
        switch (opt) {
            case 'c':
                strncpy(config->configPath, optarg, sizeof(config->configPath) - 1);
                break;
            default:
                fprintf(stderr, "использование: %s [-c путь_к_конфигу]\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }
}

void InitializeClients(void) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        Clients[i].fd = -1;
        Clients[i].length = 0;
    }
}

void AddClient(int serverFd) {
    int clientFd = accept(serverFd, NULL, NULL);
    if (clientFd < 0) return;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (Clients[i].fd == -1) {
            Clients[i].fd = clientFd;
            Clients[i].length = 0;
            #pragma clang diagnostic push
            #pragma clang diagnostic ignored "-Wdeprecated-declarations"
            printf("[лог] подключен дескриптор: %d, куча sbrk: %p\n", clientFd, sbrk(0));
            #pragma clang diagnostic pop
            fflush(stdout);
            return;
        }
    }
    close(clientFd);
}

void RemoveClient(int index) {
    if (Clients[index].fd != -1) {
        close(Clients[index].fd);
        Clients[index].fd = -1;
        Clients[index].length = 0;
    }
}

void ProcessClientData(int index) {
    ClientState *c = &Clients[index];
    char readBuf[BUFFER_SIZE];
    int bytesRead = read(c->fd, readBuf, sizeof(readBuf));

    if (bytesRead <= 0) {
        RemoveClient(index);
        return;
    }

    if (c->length + bytesRead >= BUFFER_SIZE) {
        RemoveClient(index);
        return;
    }

    memcpy(c->buffer + c->length, readBuf, bytesRead);
    c->length += bytesRead;

    int start = 0;
    for (int i = 0; i < c->length; i++) {
        if (c->buffer[i] == '\n') {
            c->buffer[i] = '\0';
            char *line = c->buffer + start;
            
            long long value = atoll(line);
            long long oldState = ServerStateValue;
            ServerStateValue += value;

            fprintf(stderr, "[сервер] получено строку: '%s', старое состояние: %lld, новое состояние: %lld\n", 
                    line, oldState, ServerStateValue);

            char response[64];
            int respLen = snprintf(response, sizeof(response), "%lld\n", ServerStateValue);
            if (write(c->fd, response, respLen) < 0) {
                RemoveClient(index);
                return;
            }
            start = i + 1;
        }
    }

    if (start > 0) {
        int remaining = c->length - start;
        if (remaining > 0) {
            memmove(c->buffer, c->buffer + start, remaining);
        }
        c->length = remaining;
    } else if (c->length > MAX_LINE_LEN) {
        RemoveClient(index);
    }
}

int main(int argc, char *argv[]) {
    AppConfig config;
    ParseServerArgs(argc, argv, &config);
    LoadSocketPath(&config);

    InitializeClients();

    int serverFd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (serverFd < 0) HandleError("ошибка создания сокета");

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, config.socketPath, sizeof(addr.sun_path) - 1);

    unlink(config.socketPath);
    if (bind(serverFd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        HandleError("ошибка bind");
    }

    if (listen(serverFd, SOMAXCONN) < 0) {
        HandleError("ошибка listen");
    }

    while (1) {
        PollFds[0].fd = serverFd;
        PollFds[0].events = POLLIN;
        int nfds = 1;

        int indexMap[MAX_CLIENTS];
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (Clients[i].fd != -1) {
                PollFds[nfds].fd = Clients[i].fd;
                PollFds[nfds].events = POLLIN;
                indexMap[nfds] = i;
                nfds++;
            }
        }

        int ret = poll(PollFds, nfds, -1);
        if (ret < 0) HandleError("ошибка вызова poll");

        if (PollFds[0].revents & POLLIN) {
            AddClient(serverFd);
        }

        for (int i = 1; i < nfds; i++) {
            if (PollFds[i].revents & (POLLIN | POLLHUP | POLLERR)) {
                ProcessClientData(indexMap[i]);
            }
        }
    }

    close(serverFd);
    return 0;
}