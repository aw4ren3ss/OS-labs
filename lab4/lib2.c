#include "lib.h"
#include <math.h>

float sin_integral(float a, float b, float e) {
    // метод трапеций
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

        area += (sinf(x) + sinf(next_x)) / 2.0f * step;
        x = next_x;
    }

    return area * sign;
}

float pi(int k) {
    // формула валлиса
    float result = 1.0f;
    for (int n = 1; n <= k; n++) {
        result *= ((4.0f * n * n) / (4.0f * n * n - 1.0f));
    }

    return 2.0f * result;
}