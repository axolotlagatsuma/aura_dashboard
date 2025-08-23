#include <microhttpd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

#include "system_info.h"

#define PORT 8888

/* ---------- Utilities ---------- */

static void add_cors_headers(struct MHD_Response *resp) {
    /* Safe even for same-origin, helpful if you open the page elsewhere */
    MHD_add_response_header(resp, "Access-Control-Allow-Origin", "*");
    MHD_add_response_header(resp, "Access-Control-Allow-Methods", "GET, HEAD, OPTIONS");
    MHD_add_response_header(resp, "Access-Control-Allow-Headers", "*");
    MHD_add_response_header(resp, "Access-Control-Max-Age", "600");
}

static const char* guess_mime(const char *path) {
    const char *dot = strrchr(path, '.');
    if (!dot) return "application/octet-stream";
    if (!strcmp(dot, ".html") || !strcmp(dot, ".htm")) return "text/html; charset=utf-8";
    if (!strcmp(dot, ".js"))   return "application/javascript; charset=utf-8";
    if (!strcmp(dot, ".css"))  return "text/css; charset=utf-8";
    if (!strcmp(dot, ".json")) return "application/json; charset=utf-8";
    if (!strcmp(dot, ".png"))  return "image/png";
    if (!strcmp(dot, ".jpg") || !strcmp(dot, ".jpeg")) return "image/jpeg";
    if (!strcmp(dot, ".gif"))  return "image/gif";
    if (!strcmp(dot, ".svg"))  return "image/svg+xml";
    if (!strcmp(dot, ".wasm")) return "application/wasm";
    if (!strcmp(dot, ".txt") || !strcmp(dot, ".glsl")) return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

/* Compute absolute path to /web plus `filename` (which should start with '/') */
static char* get_web_path(const char *filename) {
    static char base_path[PATH_MAX];
    static int initialized = 0;

    if (!initialized) {
        char exe_path[PATH_MAX];
        ssize_t len = readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
        if (len != -1) {
            exe_path[len] = '\0';
            char *last_slash = strrchr(exe_path, '/');
            if (last_slash) {
                *last_slash = '\0';
                snprintf(base_path, sizeof(base_path), "%s/web", exe_path);
            } else {
                snprintf(base_path, sizeof(base_path), "./web");
            }
        } else {
            snprintf(base_path, sizeof(base_path), "./web");
        }
        initialized = 1;
    }

    static char full_path[PATH_MAX];
    snprintf(full_path, sizeof(full_path), "%s%s", base_path, filename);
    return full_path;
}

/* Avoid directory traversal like /../ */
static int is_safe_path(const char *url_path) {
    if (strstr(url_path, "..")) return 0;
    return 1;
}

/* ---------- Responses ---------- */

static enum MHD_Result respond_text(struct MHD_Connection *c, unsigned int code, const char *body, const char *ctype) {
    struct MHD_Response *resp = MHD_create_response_from_buffer(
        body ? strlen(body) : 0,
        (void*)(body ? body : ""),
        MHD_RESPMEM_PERSISTENT
    );
    if (!resp) return MHD_NO;
    if (ctype) MHD_add_response_header(resp, "Content-Type", ctype);
    add_cors_headers(resp);
    enum MHD_Result r = MHD_queue_response(c, code, resp);
    MHD_destroy_response(resp);
    return r;
}

static enum MHD_Result serve_file(struct MHD_Connection *c, const char *url_path) {
    if (!is_safe_path(url_path)) {
        return respond_text(c, MHD_HTTP_FORBIDDEN, "403 Forbidden\n", "text/plain; charset=utf-8");
    }

    const char *file_url = url_path;
    if (strcmp(url_path, "/") == 0) file_url = "/index.html";

    char *full_path = get_web_path(file_url);
    struct stat st;
    if (stat(full_path, &st) != 0 || !S_ISREG(st.st_mode)) {
        fprintf(stderr, "Static 404: %s (%s)\n", full_path, strerror(errno));
        return respond_text(c, MHD_HTTP_NOT_FOUND, "404 Not Found\n", "text/plain; charset=utf-8");
    }

    FILE *f = fopen(full_path, "rb");
    if (!f) {
        fprintf(stderr, "Open failed: %s (%s)\n", full_path, strerror(errno));
        return respond_text(c, MHD_HTTP_INTERNAL_SERVER_ERROR, "500 Internal Server Error\n", "text/plain; charset=utf-8");
    }

    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return MHD_NO; }
    long size_long = ftell(f);
    if (size_long < 0) { fclose(f); return MHD_NO; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return MHD_NO; }

    size_t size = (size_t)size_long;
    char *buf = (char*)malloc(size);
    if (!buf) { fclose(f); return respond_text(c, MHD_HTTP_INTERNAL_SERVER_ERROR, "OOM\n", "text/plain; charset=utf-8"); }
    if (fread(buf, 1, size, f) != size) {
        fclose(f);
        free(buf);
        return respond_text(c, MHD_HTTP_INTERNAL_SERVER_ERROR, "File read error\n", "text/plain; charset=utf-8");
    }
    fclose(f);

    struct MHD_Response *resp = MHD_create_response_from_buffer(size, buf, MHD_RESPMEM_MUST_FREE);
    if (!resp) { free(buf); return MHD_NO; }
    MHD_add_response_header(resp, "Content-Type", guess_mime(full_path));
    add_cors_headers(resp);

    enum MHD_Result r = MHD_queue_response(c, MHD_HTTP_OK, resp);
    MHD_destroy_response(resp);
    return r;
}

/* ---------- API ---------- */

static enum MHD_Result serve_api_stats(struct MHD_Connection *c) {
    char *json = get_system_info_json(); /* must be malloc'ed; MHD will free it */
    if (!json) {
        return respond_text(c, MHD_HTTP_INTERNAL_SERVER_ERROR,
                            "{\"error\":\"Failed to get system info\"}",
                            "application/json; charset=utf-8");
    }

    struct MHD_Response *resp = MHD_create_response_from_buffer(strlen(json), json, MHD_RESPMEM_MUST_FREE);
    if (!resp) { free(json); return MHD_NO; }
    MHD_add_response_header(resp, "Content-Type", "application/json; charset=utf-8");
    add_cors_headers(resp);
    enum MHD_Result r = MHD_queue_response(c, MHD_HTTP_OK, resp);
    MHD_destroy_response(resp);
    return r;
}

/* ---------- Request handler ---------- */

/*
 * IMPORTANT: handle the 2-phase calling convention.
 * - First call: *con_cls == NULL  -> set it non-NULL and return MHD_YES.
 * - Subsequent call(s): do the real work.
 */
static enum MHD_Result request_handler(void *cls, struct MHD_Connection *connection,
                                       const char *url, const char *method,
                                       const char *version, const char *upload_data,
                                       size_t *upload_data_size, void **con_cls)
{
    (void)cls; (void)version; (void)upload_data;

    if (*con_cls == NULL) {
        /* Per-request init marker */
        *con_cls = (void*)1;
        return MHD_YES;
    }

    /* If client is (unexpectedly) sending a body, consume it first. */
    if (upload_data_size && *upload_data_size != 0) {
        *upload_data_size = 0;
        return MHD_YES;
    }

    /* CORS preflight */
    if (0 == strcmp(method, "OPTIONS")) {
        struct MHD_Response *resp = MHD_create_response_from_buffer(0, NULL, MHD_RESPMEM_PERSISTENT);
        if (!resp) return MHD_NO;
        add_cors_headers(resp);
        enum MHD_Result r = MHD_queue_response(connection, MHD_HTTP_NO_CONTENT, resp);
        MHD_destroy_response(resp);
        return r;
    }

    /* HEAD: return headers only (empty body) for static files, OK for health checks */
    if (0 == strcmp(method, "HEAD")) {
        /* Reuse static resolver to verify existence and MIME */
        const char *file_url = (strcmp(url, "/") == 0) ? "/index.html" : url;
        if (!is_safe_path(file_url)) {
            return respond_text(connection, MHD_HTTP_FORBIDDEN, "", NULL);
        }
        char *full_path = get_web_path(file_url);
        struct stat st;
        if (stat(full_path, &st) != 0 || !S_ISREG(st.st_mode)) {
            return respond_text(connection, MHD_HTTP_NOT_FOUND, "", NULL);
        }
        struct MHD_Response *resp = MHD_create_response_from_buffer(0, NULL, MHD_RESPMEM_PERSISTENT);
        if (!resp) return MHD_NO;
        MHD_add_response_header(resp, "Content-Type", guess_mime(full_path));
        add_cors_headers(resp);
        enum MHD_Result r = MHD_queue_response(connection, MHD_HTTP_OK, resp);
        MHD_destroy_response(resp);
        return r;
    }

    /* Only GET does real work below */
    if (0 != strcmp(method, "GET")) {
        /* Method Not Allowed for others */
        struct MHD_Response *resp = MHD_create_response_from_buffer(0, NULL, MHD_RESPMEM_PERSISTENT);
        if (!resp) return MHD_NO;
        MHD_add_response_header(resp, "Allow", "GET, HEAD, OPTIONS");
        add_cors_headers(resp);
        enum MHD_Result r = MHD_queue_response(connection, MHD_HTTP_METHOD_NOT_ALLOWED, resp);
        MHD_destroy_response(resp);
        return r;
    }

    /* ---- Routes ---- */
    if (strcmp(url, "/api/stats") == 0) {
        return serve_api_stats(connection);
    }

    /* Everything else is static under /web */
    return serve_file(connection, url);
}

int main(void) {
    printf("Checking web files...\n");
    printf("Index.html exists: %s\n", access(get_web_path("/index.html"), F_Ok) == 0 ? "Yes" : "No");
    printf("Shaders dir exists: %s\n", access(get_web_path("/shaders"), F_OK) == 0 ? "Yes" : "No");

    struct MHD_Daemon *daemon = MHD_start_daemon(
        MHD_USE_SELECT_INTERNALLY, PORT, NULL, NULL,
        &request_handler, NULL,
        MHD_OPTION_END
    );

    if (daemon == NULL) {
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
