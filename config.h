#ifndef CONFIG_H
#define CONFIG_H

#define DEFAULT_CONFIG_PATH "config"
#define MAX_LINE_LEN 10
#define BUFFER_SIZE 1024
#define MAX_CLIENTS 128

typedef struct {
    char configPath[256];
    char socketPath[256];
    int delayMs;
    char filePath[256];
} AppConfig;

void LoadSocketPath(AppConfig *config);
void HandleError(const char *message);

#endif