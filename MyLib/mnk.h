#ifndef MNK_H
#define MNK_H

#include <QObject>

class MNK
{
    Q_OBJECT
public:
    MNK();
};

class MYLIB_EXPORT LeastSquares
{
public:
    static bool linearApproximation(
        const Points& pts,
        double& a,
        double& b
        );
};


#endif // MNK_H
