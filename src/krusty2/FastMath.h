// FastMath.h
//
// The table-driven float helpers, apart from Math3D.h so that files with vector
// types of their own can use them without taking in Math3D.h's per-file
// constant vectors.
#ifndef FAST_MATH_H
#define FAST_MATH_H

// A fast square root: 0 for x == 0, otherwise the halved exponent and a
// 256-entry table indexed by the top 7 mantissa bits and the exponent's parity.
// No Newton step.
float FastSqrt(float x);

// The reciprocal square root: a 128-entry table estimate refined by two Newton
// steps, y = 0.5 * y * (3 - x*y*y).
float FastInvSqrt(float x);

// Initializes the square-root, reciprocal-square-root and trig tables.
void InitFastMath();

// The reciprocal-square-root table estimate without Newton steps.
float FastInvSqrtEstimate(float x);

#endif
