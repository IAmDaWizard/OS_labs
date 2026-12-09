#include "contracts.h"
#include <math.h>

float SinIntegral(float A, float B, float e) {
    if (e <= 0 || A > B) return NAN;
    double sum = 0;
    for (double x = A; x < B;) {
        double h = fmin(e, B - x);
        if (x + h == x) return NAN;
        sum += (sin(x) + sin(x + h)) * h / 2;
        x += h;
    }
    return (float)sum;
}

float Square(float A, float B) {
    if (A < 0 || B < 0) return NAN;
    return A * B / 2;
}
