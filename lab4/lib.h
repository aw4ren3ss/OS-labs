#ifndef __LIB_H
#define __LIB_H

// linking while compiling (prog1)
float sin_integral(float a, float b, float e);
float pi(int k);

// load with dlsym (prog2)
typedef float sin_integral_func(float a, float b, float e);
typedef float pi_func(int k);

#endif