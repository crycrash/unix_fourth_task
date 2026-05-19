#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <getopt.h>
#include <time.h>
#include <sys/time.h>
#include "config.h"

void ParseClientArgs(int argc, char *argv[], AppConfig *config) {
    int opt;
    strcpy(config->configPath, DEFAULT_CONFIG_PATH);
    config->delayMs = 0;
    config->filePath[0] = '\0';

    while ((opt = getopt(argc, argv, "c:d:f:")) != -1) {
        switch (opt) {
            case 'c':
                strncpy(config->configPath, optarg, sizeof(config->configPath) - 1);
                break;
            case 'd':
                config->delayMs = atoi(optarg);
                break;
            case 'f':
                strncpy(config->filePath, optarg, sizeof(config->filePath) - 1);
                break;
            default:
                fprintf(stderr, "использование: %s [-c конфиг] [-d задержка_мс] [-f файл]\n", argv[0]);
                exit(EXIT_FAILURE);
        }
    }
}

double GetTimeSec(void) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return tv.tv_sec + tv.tv_usec * 1e-6;
}

int main(int argc, char *argv[]) {
    AppConfig config;
    ParseClientArgs(argc, argv, &config);
    LoadSocketPath(&config);

    srand(getpid() ^ time(NULL));

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) HandleError("ошибка создания сокета клиента");

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, config.socketPath, sizeof(addr.sun_path) - 1);

    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        HandleError("ошибка подключения к сокету");
    }

    double totalDelay = 0.0;
    double startTime = GetTimeSec();

    if (config.filePath[0] != '\0') {
        FILE *file = fopen(config.filePath, "r");
        if (!file) HandleError("не удалось открыть файл с числами");

        int ch;
        int byteCounter = 0;
        int targetByte = 1 + rand() % 255;

        char sendBuf[BUFFER_SIZE];
        int bufIdx = 0;

        while ((ch = fgetc(file)) != EOF) {
            sendBuf[bufIdx++] = (char)ch;
            byteCounter++;

            if (byteCounter == targetByte || ch == '\n' || bufIdx == BUFFER_SIZE - 1) {
                if (write(fd, sendBuf, bufIdx) < 0) HandleError("ошибка отправки данных");
                bufIdx = 0;

                if (byteCounter == targetByte && config.delayMs > 0) {
                    struct timespec ts;
                    ts.tv_sec = config.delayMs / 1000;
                    ts.tv_nsec = (config.delayMs % 1000) * 1000000;
                    
                    double delayStart = GetTimeSec();
                    nanosleep(&ts, NULL);
                    totalDelay += (GetTimeSec() - delayStart);

                    byteCounter = 0;
                    targetByte = 1 + rand() % 255;
                }
            }

            if (ch == '\n') {
                int rIdx = 0;
                while (1) {
                    char c;
                    if (read(fd, &c, 1) <= 0) HandleError("ошибка чтения ответа");
                    if (c == '\n') break;
                    rIdx++;
                }
            }
        }
        fclose(file);
    } else {
        char line[64];
        if (fgets(line, sizeof(line), stdin)) {
            write(fd, line, strlen(line));
            char resp[64];
            int rIdx = 0;
            while (1) {
                char c;
                if (read(fd, &c, 1) <= 0) break;
                resp[rIdx++] = c;
                if (c == '\n') break;
            }
            resp[rIdx] = '\0';
            printf("%s", resp);
        }
    }

    double endTime = GetTimeSec();
    close(fd);

    char logName[64];
    snprintf(logName, sizeof(logName), "client_%d.log", getpid());
    FILE *log = fopen(logName, "w");
    if (log) {
        fprintf(log, "%f %f %f\n", startTime, endTime, totalDelay);
        fclose(log);
    }

    return 0;
}