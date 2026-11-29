#include <stddef.h>
#include <stdlib.h>
#include <stdio.h>

#include <unistd.h> // write
#include <dlfcn.h> // dlopen, dlsym, dlclose, RTLD_*

#include "lib.h"

static sin_integral_func* sin_integral_ptr;
static pi_func* pi_ptr;

int main(void) {
    const char* lib_paths[] = {"./lib1.so", "./lib2.so"};
    void* lib = NULL;
    int cur_lib = 0;
    // 0 - lib1
    // 1 - lib2

    const char title[] = "Program 2: runtime\n";
    write(STDOUT_FILENO, title, sizeof(title));
    
    while (1) {
        if (lib == NULL) {
            // open needed library
            lib = dlopen(lib_paths[cur_lib], RTLD_NOW);

            if (lib == NULL) {
                const char msg[] = "Library failed to load\n";
                write(STDERR_FILENO, msg, sizeof(msg));
                exit(1);
            }
            // find current address of needed func
            sin_integral_ptr = (sin_integral_func*)dlsym(lib, "sin_integral");
            if (sin_integral_ptr == NULL) {
                const char msg[] = "Failed to find sine integral func\n";
                write(STDERR_FILENO, msg, sizeof(msg));
                dlclose(lib);
                exit(1);
            }

            pi_ptr = (pi_func*)dlsym(lib, "pi");
            if (pi_ptr == NULL) {
                const char msg[] = "Failed to find pi func\n";
                write(STDERR_FILENO, msg, sizeof(msg));
                dlclose(lib);
                exit(1);
            }

            char buffer[256];
            int len = snprintf(buffer, sizeof(buffer), "Using %s\n", lib_paths[cur_lib]);
            write(STDOUT_FILENO, buffer, len);
        }

        char buffer[256];
        ssize_t bytes = read(STDIN_FILENO, buffer, sizeof(buffer));

        if (bytes == -1) {
            const char msg[] = "Error\n";
            write(STDERR_FILENO, msg, sizeof(msg));
            break;
        }
        if (bytes == 0 || buffer[0] == '\n') {
            break;
        }
        buffer[bytes] = '\0';
        if (buffer[bytes - 1] == '\n') {
            buffer[bytes - 1] = '\0';
            bytes--;
        }

        int cmd = buffer[0];
        int len;
        char result_buffer[256];
        if (cmd == '0') {
            dlclose(lib);
            lib = NULL;
            cur_lib = 1 - cur_lib;
        }
        else if (cmd == '1') {
            char* ptr = buffer + 1;
            char* end;

            float a = strtof(ptr, &end);
            if (end == ptr) {
                const char msg[] = "Incorrect input\n";
                write(STDERR_FILENO, msg, sizeof(msg));
                continue;
            }
            ptr = end;

            float b = strtof(ptr, &end);
            if (end == ptr) {
                const char msg[] = "Incorrect input\n";
                write(STDERR_FILENO, msg, sizeof(msg));
                continue;
            }
            ptr = end;

            float e = strtof(ptr, &end);
            if (end == ptr) {
                const char msg[] = "Incorrect input\n";
                write(STDERR_FILENO, msg, sizeof(msg));
                continue;
            }

            float result = sin_integral_ptr(a, b, e);
            len = snprintf(result_buffer, sizeof(result_buffer), "Sine integral is %f\n", result);
            write(STDOUT_FILENO, result_buffer, len);
        }
        else if (cmd == '2') {
            char* ptr = buffer + 1;
            char* end;

            int k = (int)strtol(ptr, &end, 10);
            if (end == ptr) {
                const char msg[] = "Incorrect input\n";
                write(STDERR_FILENO, msg, sizeof(msg));
                continue;
            }

            float result = pi_ptr(k);
            len = snprintf(result_buffer, sizeof(result_buffer), "Pi is %f\n", result);
            write(STDOUT_FILENO, result_buffer, len);
        }
        else {
            const char msg[] = "Unknown command\n";
            write(STDERR_FILENO, msg, sizeof(msg));
        }
    }
    if (lib != NULL) dlclose(lib);

    return 0;
}