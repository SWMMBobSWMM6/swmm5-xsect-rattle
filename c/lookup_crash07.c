/* EPA SWMM 5.2.4 lookup() with the two guard lines of CRASH-07 (HydroCouple/swmm-code-review,
   5-crashes/CRASH-07-xsection-lookup-nan-index/CRASH-07_swmm530.patch, Apache-2.0). */
double lookup_crash07(double x, double *table, int nItems)
{
    double  delta, x0, x1, y, y2;
    int     i;

    // --- find which segment of table contains x
    //     (x outside 0-1, or NaN, cannot be converted to a table index)
    delta = 1.0 / ((double)nItems-1);
    if ( !(x > 0.0) ) return table[0];
    if ( x > 1.0 ) return table[nItems-1];
    i = (int)(x / delta);
    if ( i >= nItems - 1 ) return table[nItems-1];

    // --- compute x at start and end of segment
    x0 = i * delta;
    x1 = ((double)i+1) * delta;

    // --- linearly interpolate a y-value
    y = table[i] + (x - x0) * (table[i+1] - table[i]) / delta;

    // --- use quadratic interpolation for low x value
    if ( i < 2 )
    {
        y2 = y + (x - x0) * (x - x1) / (delta*delta) *
             (table[i]/2.0 - table[i+1] + table[i+2]/2.0) ;
        if ( y2 > 0.0 ) y = y2;
    }
    if ( y < 0.0 ) y = 0.0;
    return y;
}
