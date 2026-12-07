// NormalDistribution.h
//
// A tabulated bell curve, for weighing how far a value lies from a mean.
#ifndef NORMAL_DISTRIBUTION_H
#define NORMAL_DISTRIBUTION_H

// The constructor fills a table with the polynomial 1 - 0.948667x + 0.2964x^2 -
// 0.030333x^3 for x = 0..3, and Lookup indexes it by |x - mean| / sigma.
class NormalDistribution {
public:
    explicit NormalDistribution(int resolution);
    ~NormalDistribution();
    float Lookup(float mean, float value, float sigma);

    float* table;   // count entries, allocated by the constructor
    int count;      // resolution + 1: table length, loop bound and scale in Lookup
};

// Points at the file's own curve; EcoSystem weighs slope and altitude with it.
extern NormalDistribution* g_SharedNormalDistribution;

#endif
