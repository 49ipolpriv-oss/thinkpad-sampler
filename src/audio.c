#include "sampler.h"
#include <alsa/asoundlib.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static pthread_t g_audio_thread;
static pthread_mutex_t g_audio_lock = PTHREAD_MUTEX_INITIALIZER;
static volatile int g_audio_running = 0;

static void generate_fallback_kit(SamplerState *st) {
    uint32_t rng = 0x1337BEEFu;

    for (int i = 0; i < NUM_PADS; i++) {
        Pad *p = &st->pads[i];
        memset(p, 0, sizeof(*p));
        p->start = 0.0f;
        p->end = 1.0f;
        p->volume = 0.9f;
        p->pitch = 0.0f;
        p->cutoff = 0.85f;
        p->resonance = 0.12f;
        p->choke_group = (i == 2 || i == 3) ? 1 : ((i >= 8 && i <= 11) ? 2 : 0);

        size_t len = (i == 0) ? (size_t)(SAMPLE_RATE * 0.35)
                   : (i == 1) ? (size_t)(SAMPLE_RATE * 0.24)
                   : (i == 2) ? (size_t)(SAMPLE_RATE * 0.07)
                   : (i == 3) ? (size_t)(SAMPLE_RATE * 0.30)
                              : (size_t)(SAMPLE_RATE * 0.28);

        p->data = (float *)calloc(len, sizeof(float));
        if (!p->data) continue;
        p->len = len;

        for (size_t s = 0; s < len; s++) {
            double t = (double)s / (double)SAMPLE_RATE;
            rng = rng * 1664525u + 1013904223u;
            float noise = ((int32_t)rng / 2147483648.0f);

            if (i == 0) {
                double f = 50.0 + 145.0 * exp(-t * 34.0);
                p->data[s] = (float)(sin(2.0 * M_PI * f * t) * exp(-t * 10.5));
            } else if (i == 1) {
                double body = sin(2.0 * M_PI * 185.0 * t) * exp(-t * 22.0) * 0.5;
                p->data[s] = (float)((noise * 0.78 + body) * exp(-t * 13.5));
            } else if (i == 2) {
                p->data[s] = (float)(noise * exp(-t * 62.0) * 0.55);
            } else if (i == 3) {
                p->data[s] = (float)(noise * exp(-t * 10.5) * 0.50);
            } else {
                double base = 110.0 * pow(2.0, (double)(i - 4) / 12.0);
                double sig = sin(2.0 * M_PI * base * t) * 0.55
                           + sin(2.0 * M_PI * base * 1.5 * t) * 0.25;
                p->data[s] = (float)(sig * exp(-t * 7.0));
            }
        }
    }

    /* Default boom-bap pattern */
    st->seq[0][0] = 1; st->seq[0][7] = 1; st->seq[0][10] = 1;
    st->seq[1][4] = 1; st->seq[1][12] = 1;
    for (int s = 0; s < NUM_STEPS; s += 2) st->seq[2][s] = 1;
    st->seq[3][14] = 1;
}

static void trigger_locked(SamplerState *st, int pad_idx, float vel) {
    if (pad_idx < 0 || pad_idx >= NUM_PADS) return;
    Pad *p = &st->pads[pad_idx];
    if (!p->data || p->len == 0) return;

    if (p->choke_group > 0) {
        for (int v = 0; v < MAX_VOICES; v++) {
            if (st->voices[v].active &&
                st->pads[st->voices[v].pad_idx].choke_group == p->choke_group) {
                st->voices[v].active = 0;
            }
        }
    }

    int slot = 0;
    for (int v = 0; v < MAX_VOICES; v++) {
        if (!st->voices[v].active) { slot = v; break; }
    }

    Voice *vc = &st->voices[slot];
    memset(vc, 0, sizeof(*vc));
    vc->active = 1;
    vc->pad_idx = pad_idx;
    vc->pos = (double)(p->start * (float)p->len);
    vc->rate = pow(2.0, (double)p->pitch / 12.0);
    vc->gain = p->volume * vel;
    p->hit_flash = 8;
}

void audio_trigger_pad(SamplerState *st, int pad_idx, float vel) {
    pthread_mutex_lock(&g_audio_lock);
    trigger_locked(st, pad_idx, vel);
    pthread_mutex_unlock(&g_audio_lock);
}

static void *audio_loop(void *arg) {
    SamplerState *st = (SamplerState *)arg;
    snd_pcm_t *pcm = NULL;

    if (snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0) {
        fprintf(stderr, "ALSA open failed\n");
        return NULL;
    }

    if (snd_pcm_set_params(pcm,
                           SND_PCM_FORMAT_S16_LE,
                           SND_PCM_ACCESS_RW_INTERLEAVED,
                           2,
                           SAMPLE_RATE,
                           1,
                           24000) < 0) {
        fprintf(stderr, "ALSA set_params failed\n");
        snd_pcm_close(pcm);
        return NULL;
    }

    int16_t out[BUFFER_FRAMES * 2];
    double step_accum = 0.0;

    while (g_audio_running) {
        pthread_mutex_lock(&g_audio_lock);

        double base_step = ((double)SAMPLE_RATE * 60.0) / ((double)st->bpm * 4.0);
        double sw = ((double)st->swing - 50.0) / 50.0;
        float local_peak = 0.0f;

        for (int i = 0; i < BUFFER_FRAMES; i++) {
            if (st->playing) {
                if (step_accum <= 0.0) {
                    int s = st->step;
                    for (int p = 0; p < NUM_PADS; p++) {
                        if (st->seq[p][s]) trigger_locked(st, p, 1.0f);
                    }
                    int next = (s + 1) % NUM_STEPS;
                    st->step = next;
                    double len = (next % 2 == 0)
                        ? base_step * (1.0 + sw * 0.5)
                        : base_step * (1.0 - sw * 0.5);
                    step_accum += len;
                }
                step_accum -= 1.0;
            } else {
                step_accum = 0.0;
            }

            float mix = 0.0f;
            for (int v = 0; v < MAX_VOICES; v++) {
                Voice *vc = &st->voices[v];
                if (!vc->active) continue;

                Pad *p = &st->pads[vc->pad_idx];
                size_t end_idx = (size_t)(p->end * (float)p->len);
                if (vc->pos >= (double)end_idx || vc->pos >= (double)p->len) {
                    vc->active = 0;
                    continue;
                }

                float smp = p->data[(size_t)vc->pos] * vc->gain;

                if (st->sp1200_mode) {
                    /* Resample-and-hold at 26.04 kHz + 12-bit + SSM2044 filter */
                    vc->sp_accum += (SP1200_RATE / (double)SAMPLE_RATE);
                    if (vc->sp_accum >= 1.0) {
                        vc->sp_accum -= 1.0;
                        float q = dsp_sp1200_quantize(smp);
                        vc->sp_hold = dsp_ssm_filter(&vc->flt, q, p->cutoff, p->resonance);
                    }
                    mix += vc->sp_hold;
                } else {
                    mix += smp;
                }

                vc->pos += vc->rate;
            }

            mix = dsp_soft_limit(mix * st->master_vol);
            float a = fabsf(mix);
            if (a > local_peak) local_peak = a;

            int16_t s16 = (int16_t)(mix * 32767.0f);
            out[i * 2] = s16;
            out[i * 2 + 1] = s16;
        }

        if (local_peak > st->peak_meter) st->peak_meter = local_peak;
        else st->peak_meter *= 0.88f;

        pthread_mutex_unlock(&g_audio_lock);

        snd_pcm_sframes_t wr = snd_pcm_writei(pcm, out, BUFFER_FRAMES);
        if (wr < 0) snd_pcm_prepare(pcm);
    }

    snd_pcm_close(pcm);
    return NULL;
}

int audio_init(SamplerState *st) {
    generate_fallback_kit(st);
    g_audio_running = 1;
    if (pthread_create(&g_audio_thread, NULL, audio_loop, st) != 0) {
        g_audio_running = 0;
        return -1;
    }
    return 0;
}

void audio_shutdown(SamplerState *st) {
    g_audio_running = 0;
    pthread_join(g_audio_thread, NULL);
    for (int i = 0; i < NUM_PADS; i++) {
        free(st->pads[i].data);
        st->pads[i].data = NULL;
    }
}
