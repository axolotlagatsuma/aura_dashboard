#include <stdio.h>
#include <unistd.h>
#include "system_info.h"

int main() {
    char *path = get_web_path("/index.html");
    printf("Web path: %s\n", path);

    if (access(path, F_OK) == 0) {
        printf("✓ index.html exists\n");
    } else {
        printf("✗ index.html missing\n");
    }

    path = get_web_path("/shaders/waves.frag");
    if (access(path, F_OK) == 0) {
        printf("✓ waves.frag exists\n");
    } else {
        printf("✗ waves.frag missing\n");
    }

    return 0;
}