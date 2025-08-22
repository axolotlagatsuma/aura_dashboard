#ifndef SYSTEM_INFO_H
#define SYSTEM_INFO_H

#define MAX_SERVICES 50
#define SERVICE_NAME_LENGTH 50
#define KERNEL_VERSION_LENGTH 100
#define JSON_BUFFER_SIZE 4096

typedef struct {
    long uptime;
    float cpu_usage;
    float memory_usage;
    float disk_usage;
    char kernel[KERNEL_VERSION_LENGTH];
    int packages;
    char services[MAX_SERVICES][SERVICE_NAME_LENGTH];
    int service_count;
} SystemInfo;

int get_system_info(SystemInfo *info);
char* get_system_info_json(void);

#endif