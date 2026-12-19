/* Calls EPA SWMM 5.2.4's lookup() on A_Circ with a few depth ratios, one per run.
   Usage: ./crash_demo 0.5 | -1 | 1e12 | nan */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "tables.h"
double lookup(double x, double *table, int nItems);
int main(int argc, char **argv){
    if (argc < 2) return 2;
    double x = strcmp(argv[1], "nan") == 0 ? NAN : atof(argv[1]);
    double delta = 1.0 / 50.0;
    printf("y/yFull = %g   (int)(x/delta) = %d   ", x, (int)(x / delta));
    fflush(stdout);
    printf("A/Afull = %.17g\n", lookup(x, A_Circ, 51));
    return 0;
}
