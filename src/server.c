#include <microhttpd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <unistd.h>
#include "system_info.h"

#define PORT 8888

// Get the absolute path to the web directory
static char* get_web_path(const char *filename) {
    static char base_path[PATH_MAX];
    static int initialized = 0;

    if (!initialized) {
        // Get the executable path
        char exe_path[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
        if (len != -1) {
            exe_path[len] = '\0';
            // Remove the executable name to get the directory
            char *last_slash = strrchr(exe_path, '/');
            if (last_slash) {
                *last_slash = '\0';
                snprintf(base_path, sizeof(base_path), "%s/web", exe_path);
            } else {
                snprintf(base_path, sizeof(base_path), "./web");
            }
        } else {
            // Fallback: use current directory
            snprintf(base_path, sizeof(base_path), "./web");
        }
        initialized = 1;
    }

    // Build the full path
    static char full_path[PATH_MAX];
    snprintf(full_path, sizeof(full_path), "%s%s", base_path, filename);

    return full_path;
}

static enum MHD_Result serve_api_stats(struct MHD_Connection *connection) {
    char *json = get_system_info_json();
    if (json == NULL) {
        const char *error = "{\"error\":\"Failed to get system info\"}";
        struct MHD_Response *response = MHD_create_response_from_buffer(
            strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
        enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_INTERNAL_SERVER_ERROR, response);
        MHD_destroy_response(response);
        return ret;
    }

    struct MHD_Response *response = MHD_create_response_from_buffer(
        strlen(json), (void*)json, MHD_RESPMEM_MUST_FREE);
    MHD_add_response_header(response, "Content-Type", "application/json");
    MHD_add_response_header(response, "Access-Control-Allow-Origin", "*");
    enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
    MHD_destroy_response(response);

    return ret;
}

static enum MHD_Result serve_file(struct MHD_Connection *connection, const char *filename, const char *content_type) {
    char *full_path = get_web_path(filename);
    printf("Trying to serve: %s\n", full_path);

    FILE *file = fopen(full_path, "rb");
    if (!file) {
        printf("File not found: %s\n", full_path);
        return MHD_NO;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);

    char *buffer = malloc(size);
    if (!buffer) {
        fclose(file);
        return MHD_NO;
    }

    fread(buffer, 1, size, file);
    fclose(file);

    struct MHD_Response *response = MHD_create_response_from_buffer(
        size, buffer, MHD_RESPMEM_MUST_FREE);
    MHD_add_response_header(response, "Content-Type", content_type);
    enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_OK, response);
    MHD_destroy_response(response);

    return ret;
}

static enum MHD_Result request_handler(void *cls, struct MHD_Connection *connection,
                          const char *url, const char *method,
                          const char *version, const char *upload_data,
                          size_t *upload_data_size, void **con_cls) {
    (void)cls; (void)version; (void)upload_data; (void)upload_data_size; (void)con_cls;

    if (strcmp(method, "GET") != 0) return MHD_NO;

    if (strcmp(url, "/api/stats") == 0) {
        return serve_api_stats(connection);
    } else if (strcmp(url, "/") == 0) {
        return serve_file(connection, "/index.html", "text/html");
    } else if (strcmp(url, "/dashboard.js") == 0) {
        return serve_file(connection, "/dashboard.js", "application/javascript");
    } else if (strcmp(url, "/style.css") == 0) {
        return serve_file(connection, "/style.css", "text/css");
    } else if (strncmp(url, "/shaders/", 9) == 0) {
        return serve_file(connection, url, "text/plain");
    }

    // Not found
    const char *error = "404 Not Found";
    struct MHD_Response *response = MHD_create_response_from_buffer(
        strlen(error), (void*)error, MHD_RESPMEM_PERSISTENT);
    enum MHD_Result ret = MHD_queue_response(connection, MHD_HTTP_NOT_FOUND, response);
    MHD_destroy_response(response);
    return ret;
}

int main() {
    struct MHD_Daemon *daemon;

    // First, let's check if web files exist
    printf("Checking web files...\n");
    printf("Index.html exists: %s\n", access(get_web_path("/index.html"), F_OK) == 0 ? "Yes" : "No");
    printf("Shaders dir exists: %s\n", access(get_web_path("/shaders"), F_OK) == 0 ? "Yes" : "No");

    daemon = MHD_start_daemon(MHD_USE_SELECT_INTERNALLY, PORT, NULL, NULL,
                             &request_handler, NULL, MHD_OPTION_END);
    if (NULL == daemon) {
        fprintf(stderr, "Failed to start server\n");
        return 1;
    }

    printf("Server running on http://localhost:%d\n", PORT);
    printf("Web root: %s\n", get_web_path(""));
    printf("Press Enter to stop the server...\n");
    getchar();

    MHD_stop_daemon(daemon);
    return 0;
}
