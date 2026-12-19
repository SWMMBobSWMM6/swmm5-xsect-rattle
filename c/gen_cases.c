/* Runs EPA's lookup() and prints (x bits, result bits) pairs as AnTT list entries. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include "tables.h"
double lookup(double x, double *table, int nItems);
double lookup_crash07(double x, double *table, int nItems);
#ifdef GUARDED
#define LOOKUP lookup_crash07
#else
#define LOOKUP lookup
#endif
static uint64_t bits(double d){ uint64_t b; memcpy(&b,&d,8); return b; }
static uint64_t s = 0x9E3779B97F4A7C15ull;
static double rnd(void){ s ^= s<<13; s ^= s>>7; s ^= s<<17; return (double)(s>>11) * 0x1.0p-53; }
int main(int argc, char **argv){
    double xs[4096]; int n=0;
    /* segment ends k/50 and their float neighbours, the low-end quadratic, and the top */
    for (int k=0;k<=51;k++){ double v=k/50.0; xs[n++]=v; if(k) xs[n++]=nextafter(v,0); xs[n++]=nextafter(v,2); }
    double fixed[] = {1e-300,1e-9,1e-6,0.001,0.005,0.01,0.015,0.025,0.03,0.035,0.0399,0.04,0.0401,
                      0.1,0.25,1.0/3,0.5,2.0/3,0.75,0.9,0.95,0.98,0.99,0.999,0.9999999,1.5,2,1000,33554432};
    for (unsigned k=0;k<sizeof fixed/sizeof *fixed;k++) xs[n++]=fixed[k];
#ifdef GUARDED
    /* inputs EPA's lookup() can't take: NaN, infinities, negatives, -0.0, and values past INT_MAX * delta */
    double hostile[] = {NAN, -NAN, INFINITY, -INFINITY, -1.0, -0.5, -0.02, -0.0199999, -0.01, -0.0,
                        -4.9e-324, 1.0000000000000002, 1e12, 5e27, 1e308};
    for (unsigned k=0;k<sizeof hostile/sizeof *hostile;k++) xs[n++]=hostile[k];
#endif
    int nr = argc>1 ? atoi(argv[1]) : 100;
    for (int k=0;k<nr;k++) xs[n++]=rnd()*1.05;
    const char *names[]={"A_Circ","Y_Circ","R_Circ"}; double *tabs[]={A_Circ,Y_Circ,R_Circ};
    for (int t=0;t<3;t++){
        printf("-- %s\n", names[t]);
        for (int k=0;k<n;k++){
            double r = LOOKUP(xs[k], tabs[t], 51);
            printf("%s(0x%llx, 0x%llx)\n", k? ", ":"[ ", (unsigned long long)bits(xs[k]), (unsigned long long)bits(r));
        }
        printf("]\n");
    }
    fprintf(stderr,"%d points per table\n", n);
}
