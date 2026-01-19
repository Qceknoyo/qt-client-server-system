#include "mylib.h"
#include <math.h>

// вспомогательная функция
static int calculateWithX(const double* x_array, const double* y_array, int count, double* a, double* b) {
    if (!x_array || !y_array || count < 2 || !a || !b) return 0;

    double sumX = 0.0, sumY = 0.0, sumXY = 0.0, sumX2 = 0.0;

    for (int i = 0; i < count; i++) {
        double x = x_array[i];
        double y = y_array[i];
        sumX += x;
        sumY += y;
        sumXY += x * y;
        sumX2 += x * x;
    }

    double denominator = count * sumX2 - sumX * sumX;
    if (fabs(denominator) < 1e-10) return 0;

    *b = (count * sumXY - sumX * sumY) / denominator;
    *a = (sumY - (*b) * sumX) / count;

    return 1;
}

// главная функция
MYLIB_EXPORT int calculateAllCoefficients(
    const double* flow_array,
    const double* conc_array,
    const double* level_array,
    int count,
    double* a_conc, double* b_conc,
    double* a_level, double* b_level)
{
    if (!flow_array || !conc_array || !level_array || count < 2 ||
        !a_conc || !b_conc || !a_level || !b_level) {
        return 0;
    }

    // концентрация
    if (!calculateWithX(flow_array, conc_array, count, a_conc, b_conc)) {
        return 0;
    }

    // уровень
    if (!calculateWithX(flow_array, level_array, count, a_level, b_level)) {
        return 0;
    }

    return 1;
}
