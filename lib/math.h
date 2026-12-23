#ifndef MATH_H
#define MATH_H
#define M_PI 3.14159265358979323846
#define M_PI_2 1.57079632679489661923
#define M_E 2.71828182845904523536
#define M_LN2 0.69314718055994530942
#define M_SQRT2 1.41421356237309504880
#define HUGE_VAL (1e308 * 10)
#define INFINITY HUGE_VAL
#define NAN (INFINITY - INFINITY)
double fabs(double x); double sqrt(double x); double floor(double x); double ceil(double x); double trunc(double x); double round(double x); double fmod(double x, double y); double modf(double x, double *whole); double frexp(double x, int *e); double ldexp(double x, int e);
double sin(double x); double cos(double x); double tan(double x); double asin(double x); double acos(double x); double atan(double x); double atan2(double y, double x); double sinh(double x); double cosh(double x); double tanh(double x);
double exp(double x); double log(double x); double log10(double x); double log2(double x); double pow(double x, double y); double hypot(double x, double y);
int isnan(double x); int isinf(double x);
#endif
