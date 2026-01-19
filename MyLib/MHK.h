#ifndef MHK_H
#define MHK_H

class MYLIB_EXPORT LeastSquares
{
public:
    static bool linearApproximation(
        const Points& pts,
        double& a,
        double& b
        );
};

#endif // MHK_H
