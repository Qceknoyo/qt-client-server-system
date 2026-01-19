
#ifndef MYLIB_H
#define MYLIB_H

#include "MyLib_global.h"

#ifdef __cplusplus
extern "C" {
#endif

MYLIB_EXPORT int calculateAllCoefficients(
    const double* flow_array,
    const double* conc_array,
    const double* level_array,
    int count,
    double* a_conc, double* b_conc,
    double* a_level, double* b_level);

#ifdef __cplusplus
}
#endif

#endif // MYLIB_H
