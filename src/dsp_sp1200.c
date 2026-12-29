#include "sampler.h"
#include <math.h>

float dsp_sp1200_quantize(float x) {
    /* Subtle analog input drive before 12-bit truncation */
    if (x > 1.2f) x = 1.2f;
    if (x < -1.2f) x = -1.2f;
    x = tanhf(x * 1.15f) / 1.15f;

    /* 12-bit signed levels (-2048..2047) */
    const float levels = 2048.0f;
    return floorf(x * levels + 0.5f) / levels;
}

float dsp_ssm_filter(SsmFilter *f, float input, float cutoff, float res) {
    if (cutoff < 0.03f) cutoff = 0.03f;
    if (cutoff > 0.99f) cutoff = 0.99f;
    if (res < 0.0f) res = 0.0f;
    if (res > 0.85f) res = 0.85f;

    float fb = res + res / (1.0f - cutoff * 0.5f + 0.001f);
    if (fb > 3.2f) fb = 3.2f;

    float driven = input - fb * (f->z2 - input * 0.1f);
    f->z1 += cutoff * (driven - f->z1);
    f->z2 += cutoff * (f->z1 - f->z2);
    return f->z2;
}

float dsp_soft_limit(float x) {
    if (x > 0.95f) return 0.95f + 0.05f * tanhf((x - 0.95f) * 4.0f);
    if (x < -0.95f) return -0.95f + 0.05f * tanhf((x + 0.95f) * 4.0f);
    return x;
}
