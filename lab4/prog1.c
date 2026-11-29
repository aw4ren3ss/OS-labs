#include <stdlib.h>
#include <stdio.h>

#include <unistd.h>

#include "lib.h"

int main(void) {
    const char title[] = "Program 1: linktime\n";
    write(STDOUT_FILENO, title, sizeof(title));
    
    while (1) {
        char buffer[256];
        ssize_t bytes = read(STDIN_FILENO, buffer, sizeof(buffer));

        if (bytes == -1) {
            const char msg[] = "Error\n";
            write(STDERR_FILENO, msg, sizeof(msg));
            exit(1);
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

        if (cmd == '1') {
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

            float result = sin_integral(a, b, e);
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

            float result = pi(k);
            len = snprintf(result_buffer, sizeof(result_buffer), "Pi is %f\n", result);
            write(STDOUT_FILENO, result_buffer, len);
        }
        else {
            const char msg[] = "Unknown command\n";
            write(STDERR_FILENO, msg, sizeof(msg));
        }
    }
    return 0;
}