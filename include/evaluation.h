#pragma once
#include <stdint.h>

struct Sample {
    uint32_t time;
    float force;
    float travel;
};

bool evaluate(
    const Sample* s,
    int n,
    float L0,
    float PROBE_AREA,
    float KM,
    float& E
);