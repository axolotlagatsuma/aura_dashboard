#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include "system_info.h"

static long get_uptime() {
    FILE *fp = fopen("/proc/uptime", "r");
    if (fp == NULL) return 0;

    double uptime;
    fscanf(fp, "%lf", &uptime);
    fclose(fp);

    return (long)uptime;
}

static float calculate_cpu_usage(unsigned long long *prev_total, unsigned long long *prev_idle) {
    FILE *fp = fopen("/proc/stat", "r");
    if (fp == NULL) return 0;

    char cpu[5];
    unsigned long long user, nice, system, idle, iowait, irq, softirq;
    fscanf(fp, "%s %llu %llu %llu %llu %llu %llu %llu",
           cpu, &user, &nice, &system, &idle, &iowait, &irq, &softirq);
    fclose(fp);

    unsigned long long total = user + nice + system + idle + iowait + irq + softirq;
    unsigned long long total_diff = total - *prev_total;
    unsigned long long idle_diff = idle - *prev_idle;

    *prev_total = total;
    *prev_idle = idle;

    if (total_diff == 0) return 0;

    return 100.0f * (1.0f - (float)idle_diff / total_diff);
}

static float get_cpu_usage() {
    static unsigned long long prev_total = 0, prev_idle = 0;

    // First call - initialize values
    if (prev_total == 0 && prev_idle == 0) {
        FILE *fp = fopen("/proc/stat", "r");
        if (fp == NULL) return 0;

        char cpu[5];
        unsigned long long user, nice, system, idle, iowait, irq, softirq;
        fscanf(fp, "%s %llu %llu %llu %llu %llu %llu %llu",
               cpu, &user, &nice, &system, &idle, &iowait, &irq, &softirq);
        fclose(fp);

        prev_total = user + nice + system + idle + iowait + irq + softirq;
        prev_idle = idle;

        // Sleep briefly to get a delta
        usleep(100000);
    }

    return calculate_cpu_usage(&prev_total, &prev_idle);
}

static float get_memory_usage() {
    FILE *fp = fopen("/proc/meminfo", "r");
    if (fp == NULL) return 0;

    char key[20];
    unsigned long value;
    unsigned long mem_total = 0, mem_free = 0, buffers = 0, cached = 0;

    while (fscanf(fp, "%s %lu kB", key, &value) == 2) {
        if (strcmp(key, "MemTotal:") == 0) mem_total = value;
        else if (strcmp(key, "MemFree:") == 0) mem_free = value;
        else if (strcmp(key, "Buffers:") == 0) buffers = value;
        else if (strcmp(key, "Cached:") == 0) cached = value;
    }
    fclose(fp);

    if (mem_total == 0) return 0;

    unsigned long used = mem_total - mem_free - buffers - cached;
    return 100.0f * used / mem_total;
}

static float get_disk_usage() {
    struct statvfs stat;
    if (statvfs("/", &stat) != 0) return 0;

    unsigned long long total = stat.f_blocks * stat.f_frsize;
    unsigned long long free = stat.f_bfree * stat.f_frsize;

    if (total == 0) return 0;

    return 100.0f * (total - free) / total;
}

static void get_kernel_version(char *buffer, int length) {
    struct utsname uts;
    uname(&uts);
    snprintf(buffer, length, "%s %s", uts.sysname, uts.release);
}

static int get_package_count() {
    FILE *fp = popen("pacman -Qq | wc -l", "r");
    if (fp == NULL) return 0;

    int count;
    fscanf(fp, "%d", &count);
    pclose(fp);

    return count;
}

static int get_running_services(char services[MAX_SERVICES][SERVICE_NAME_LENGTH]) {
    FILE *fp = popen("systemctl list-units --type=service --state=running --no-legend | awk '{print $1}'", "r");
    if (fp == NULL) return 0;

    int count = 0;
    char line[SERVICE_NAME_LENGTH];

    while (fgets(line, sizeof(line), fp) != NULL && count < MAX_SERVICES) {
        // Remove trailing newline
        line[strcspn(line, "\n")] = 0;
        strncpy(services[count], line, SERVICE_NAME_LENGTH);
        count++;
    }

    pclose(fp);
    return count;
}

int get_system_info(SystemInfo *info) {
    if (info == NULL) return 0;

    info->uptime = get_uptime();
    info->cpu_usage = get_cpu_usage();
    info->memory_usage = get_memory_usage();
    info->disk_usage = get_disk_usage();
    get_kernel_version(info->kernel, KERNEL_VERSION_LENGTH);
    info->packages = get_package_count();
    info->service_count = get_running_services(info->services);

    return 1;
}

char* get_system_info_json(void) {
    SystemInfo info;
    if (!get_system_info(&info)) return NULL;

    char *json = malloc(JSON_BUFFER_SIZE);
    if (json == NULL) return NULL;

    // Start JSON
    snprintf(json, JSON_BUFFER_SIZE,
        "{\"uptime\":%ld,\"cpu_usage\":%.2f,\"memory_usage\":%.2f,\"disk_usage\":%.2f,\"kernel\":\"%s\",\"packages\":%d,\"services\":[",
        info.uptime, info.cpu_usage, info.memory_usage, info.disk_usage, info.kernel, info.packages);

    // Add services
    int offset = strlen(json);
    for (int i = 0; i < info.service_count; i++) {
        if (i > 0) {
            offset += snprintf(json + offset, JSON_BUFFER_SIZE - offset, ",");
        }
        offset += snprintf(json + offset, JSON_BUFFER_SIZE - offset, "\"%s\"", info.services[i]);
    }

    // Close JSON
    snprintf(json + offset, JSON_BUFFER_SIZE - offset, "]}");

    return json;
}