/* Writes AnTT case lists for tabular_getdSdA() (S_Egg) and circular critical depth, from
   xsect_part2.c built stock or with -DCRASH07. Each case is a list of 64-bit patterns:
     dSdA:  [a, aFull, sFull, result]
     ycrit: [yFull, aFull, wMax, q, y_est, result]   with y_est = 1.01 * pow(q2g / yFull, 1/4) */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include "tables.h"
#define PI 3.141592653589793
typedef struct { double yFull, aFull, wMax, sFull; } TXsect;
double tabular_getdSdA(TXsect* xsect, double a, double *table, int nItems);
double circ_getYcrit(TXsect* xsect, double q, double y_est);
static uint64_t b(double d){ uint64_t u; memcpy(&u,&d,8); return u; }
static uint64_t s = 0x2545F4914F6CDD1Dull;
static double rnd(void){ s ^= s<<13; s ^= s>>7; s ^= s<<17; return (double)(s>>11) * 0x1.0p-53; }
static int first;
static void sep(void){ printf(first ? "[ " : ", "); first = 0; }
int main(void){
#ifdef CRASH07
    const int hostile = 1;
#else
    const int hostile = 0;
#endif
    double yfulls[] = {0.5, 1.0, 1.5, 3.0, 6.0, 10.0};
    /* --- dSdA on the egg table */
    printf("-- dSdA\n"); first = 1;
    for (int k=0;k<6;k++){
        double y = yfulls[k];
        TXsect x = { y, 0.5105*y*y, 0, 0 };
        x.sFull = x.aFull * pow(0.1931*y, 2./3.);
        double as[64]; int n=0;
        for (int j=0;j<=50;j+=5) as[n++] = x.aFull * j / 50.0;
        as[n++] = x.aFull * 1e-9; as[n++] = x.aFull * 1.2;
        for (int j=0;j<8;j++) as[n++] = x.aFull * rnd();
        if (hostile) { as[n++]=NAN; as[n++]=-1.0; as[n++]=-x.aFull; as[n++]=INFINITY; as[n++]=-INFINITY; as[n++]=1e300; as[n++]=-0.0; }
        for (int j=0;j<n;j++){ double r = tabular_getdSdA(&x, as[j], S_Egg, 51);
            sep(); printf("[ 0x%llx, 0x%llx, 0x%llx, 0x%llx ]\n", (unsigned long long)b(as[j]), (unsigned long long)b(x.aFull), (unsigned long long)b(x.sFull), (unsigned long long)b(r)); }
    }
    printf("]\n");
    /* --- circular critical depth */
    printf("-- ycrit\n"); first = 1;
    for (int k=0;k<6;k++){
        double y = yfulls[k];
        TXsect x = { y, PI / 4.0 * y * y, y, 0 };
        double qfull = x.aFull * sqrt(32.2 * x.aFull / x.wMax);   /* rough scale of critical flows */
        double qs[64]; int n=0;
        double fr[] = {1e-12, 1e-6, 1e-3, 0.01, 0.05, 0.1, 0.25, 0.5, 0.75, 1.0, 1.5, 3.0, 10.0};
        for (unsigned j=0;j<sizeof fr/sizeof *fr;j++) qs[n++] = qfull * fr[j];
        for (int j=0;j<10;j++) qs[n++] = qfull * 2.0 * rnd();
        qs[n++] = 0.0; qs[n++] = -qfull * 0.3; qs[n++] = INFINITY;
        if (hostile) { qs[n++] = NAN; qs[n++] = -NAN; }
        for (int j=0;j<n;j++){
            double q = qs[j], q2g = q*q/32.2;
            double y_est = 1.01 * pow(q2g / x.yFull, 1./4.);
            double r = circ_getYcrit(&x, q, y_est);
            sep(); printf("[ 0x%llx, 0x%llx, 0x%llx, 0x%llx, 0x%llx, 0x%llx ]\n", (unsigned long long)b(x.yFull), (unsigned long long)b(x.aFull),
                   (unsigned long long)b(x.wMax), (unsigned long long)b(q), (unsigned long long)b(y_est), (unsigned long long)b(r));
        }
    }
    printf("]\n");
    return 0;
}
