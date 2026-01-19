#include "mnk.h"

MNK::MNK() {}

bool LeastSquares::linearApproximation(
    const Points& pts,
    double& a,
    double& b)
{
    size_t n = pts.size();
    if (n < 2) return false;

    const auto& x = pts.getX();
    const auto& y = pts.getY();

    double sumX = 0, sumY = 0, sumXY = 0, sumXX = 0;

    for (size_t i = 0; i < n; ++i)
    {
        sumX += x[i];
        sumY += y[i];
        sumXY += x[i] * y[i];
        sumXX += x[i] * x[i];
    }

    double denom = n * sumXX - sumX * sumX;
    if (denom == 0) return false;

    a = (n * sumXY - sumX * sumY) / denom;
    b = (sumY - a * sumX) / n;

    return true;
}
