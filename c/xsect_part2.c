/* tabular_getdSdA(), getQcritical(), getYcritEnum() and the default (non-analytic) branch of
   xsect_getYcrit() from EPA SWMM 5.2.4 src/solver/xsect.c, with only these changes:
   - TXsect is cut down to the four fields these functions read;
   - xsect_getAofY() and xsect_getWofY() keep only their CIRCULAR branch;
   - the critical-depth estimate y = 1.01 * pow(q2g / yFull, 1/4) is passed in as y_est, because
     pow() is not correctly rounded and so has no exact IEEE spec; everything after it is verbatim.
   With -DCRASH07 the two guards of CRASH-07_swmm530.patch (HydroCouple/swmm-code-review,
   Apache-2.0) are applied. */
#include <math.h>
#include "tables.h"
#define GRAVITY 32.2
#define SQR(x) ((x) * (x))
#define MIN(x,y) (((x)<=(y)) ? (x) : (y))
typedef struct { double yFull, aFull, wMax, sFull; } TXsect;
typedef struct { TXsect* xsect; double qc; } TXsectStar;
double lookup(double x, double *table, int nItems);

double xsect_getAofY(TXsect *xsect, double y)
{
    double yNorm = y / xsect->yFull;
    if ( y <= 0.0 ) return 0.0;
    return xsect->aFull * lookup(yNorm, A_Circ, 51);
}

double xsect_getWofY(TXsect *xsect, double y)
{
    double yNorm = y / xsect->yFull;
    return xsect->wMax * lookup(yNorm, W_Circ, 51);
}

double tabular_getdSdA(TXsect* xsect, double a, double *table, int nItems)
{
    int    i;
    double alpha = a / xsect->aFull;
    double delta = 1.0 / ((double)nItems-1);
    double dSdA;

    // --- find which segment of table contains alpha
#ifdef CRASH07
    if ( !(alpha > 0.0) ) i = 0;
    else if ( alpha > 1.0 ) i = nItems - 2;
    else i = (int)(alpha / delta);
#else
    i = (int)(alpha / delta);
#endif
    if ( i >= nItems - 1 ) i = nItems - 2;

    // --- compute slope from this interval of table
    dSdA = (table[i+1] - table[i]) / delta;

    // --- convert slope to un-normalized value
    return dSdA * xsect->sFull / xsect->aFull;
}

double getQcritical(double yc, void* p)
{
    double a, w, qc;
    TXsectStar* xsectStar;

    xsectStar = (TXsectStar *)p;
    a = xsect_getAofY(xsectStar->xsect, yc);
    w = xsect_getWofY(xsectStar->xsect, yc);
    qc = -xsectStar->qc;
    if ( w > 0.0 )  qc = a * sqrt(GRAVITY * a / w) - xsectStar->qc;
    return qc;
}

double getYcritEnum(TXsect* xsect, double q, double y0)
{
    double     q0, dy, qc, yc;
    int        i1, i;
    TXsectStar xsectStar;

    dy = xsect->yFull / 25.;
    i1 = (int)(y0 / dy);

    xsectStar.xsect = xsect;
    xsectStar.qc = 0.0;
    q0 = getQcritical(i1*dy, &xsectStar);

    if ( q0 < q )
    {
        yc = xsect->yFull;
        for ( i = i1+1; i <= 25; i++)
        {
            qc = getQcritical(i*dy, &xsectStar);
            if ( qc >= q )
            {
                yc = ( (q-q0) / (qc - q0) + ((double)i-1) ) * dy;
                break;
            }
            q0 = qc;
        }
    }
    else
    {
        yc = 0.0;
        for ( i = i1-1; i >= 0; i--)
        {
            qc = getQcritical(i*dy, &xsectStar);
            if ( qc < q )
            {
                yc = ( (q-qc) / (q0-qc) + (double)i ) * dy;
                break;
            }
            q0 = qc;
        }
    }
    return yc;
}

/* xsect_getYcrit(), CIRCULAR: the default branch with the area ratio r = 1. */
double circ_getYcrit(TXsect* xsect, double q, double y_est)
{
    double q2g = SQR(q) / GRAVITY;
    double y;

    if ( q2g == 0.0 ) return 0.0;
    y = y_est;                                   /* = 1.01 * pow(q2g / xsect->yFull, 1./4.) */
#ifdef CRASH07
    if ( !(y < xsect->yFull) ) y = 0.97 * xsect->yFull;    // also NaN
#else
    if (y >= xsect->yFull) y = 0.97 * xsect->yFull;
#endif
    y = getYcritEnum(xsect, q, y);
    return MIN(y, xsect->yFull);
}
