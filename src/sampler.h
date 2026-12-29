#ifndef SAMPLER_H
#define SAMPLER_H

#include <stdint.h>
#include <stddef.h>

#define SAMPLE_RATE    44100
#define BUFFER_FRAMES  256
#define NUM_PADS       16
#define NUM_STEPS      16
#define MAX_VOICES     24
#define SP1200_RATE    26040.0

typedef struct {
    float z1;
    float z2;
} SsmFilter;

typedef struct {
    float *data;
    size_t len;
    float start;       /* 0.0 - 1.0 */
    float end;         /* 0.0 - 1.0 */
    float volume;      /* 0.0 - 2.0 */
    float pitch;       /* semitones -24..+24 */
    float cutoff;      /* 0.05 - 1.0 (SSM2044-style LPF) */
    float resonance;   /* 0.0 - 0.85 */
    int   choke_group; /* 0 = none, 1..4 */
    uint32_t hit_flash;
} Pad;

typedef struct {
    int       active;
    int       pad_idx;
    double    pos;
    double    rate;
    float     gain;
    double    sp_accum;
    float     sp_hold;
    SsmFilter flt;
} Voice;

typedef struct {
    Pad       pads[NUM_PADS];
    Voice     voices[MAX_VOICES];
    uint8_t   seq[NUM_PADS][NUM_STEPS];
    volatile int playing;
    volatile int sp1200_mode;
    volatile int step;
    volatile int sel_pad;
    volatile int cursor_step;
    volatile float bpm;
    volatile float swing;     /* 50.0 - 74.0 */
    volatile float master_vol;
    volatile float peak_meter;
} SamplerState;

/* DSP */
float dsp_sp1200_quantize(float x);
float dsp_ssm_filter(SsmFilter *f, float input, float cutoff, float res);
float dsp_soft_limit(float x);

/* Audio */
int  audio_init(SamplerState *st);
void audio_trigger_pad(SamplerState *st, int pad_idx, float vel);
void audio_shutdown(SamplerState *st);

#endif
