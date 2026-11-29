#include "lib.h"
#include <math.h>

float sin_integral(float a, float b, float e) {
    // метод средних прямоугольников
    if (e <= 0.0f) return 0.0f;

    float sign = 1.0f;
    if (a > b) {
        float temp = a;
        a = b;
        b = temp;
        sign = -1.0f;
    }

    float area = 0.0f;
    float x = a;
    while (x < b) {
        float next_x = x + e;
        if (next_x > b) {
            next_x = b;
        }
        float step = next_x - x;

        area += sinf(x + step / 2.0f) * step;
        x = next_x;
    }

    return area * sign;
}

float pi(int k) {
    // ряд лейбница
    float sum = 0.0f;
    float sign = 1.0f;
    for (int n = 0; n < k; n++) {
        sum += (sign / (2.0f * n + 1.0f));
        sign = -sign;
    }

    return 4.0f * sum;
}