#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"

void HandleError(const char *message) {
    perror(message);
    exit(EXIT_FAILURE);
}

void LoadSocketPath(AppConfig *config) {
    FILE *file = fopen(config->configPath, "r");
    if (!file) {
        HandleError("не удалось открыть файл конфигурации");
    }
    if (!fgets(config->socketPath, sizeof(config->socketPath), file)) {
        HandleError("не удалось прочитать путь к сокету");
    }
    config->socketPath[strcspn(config->socketPath, "\r\n")] = '\0';
    fclose(file);
}