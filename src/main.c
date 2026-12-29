#include "sampler.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

static void draw_rect(SDL_Renderer *r, int x, int y, int w, int h,
                      uint8_t cr, uint8_t cg, uint8_t cb, uint8_t ca) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, ca);
    SDL_Rect rc = { x, y, w, h };
    SDL_RenderFillRect(r, &rc);
}

static void draw_border(SDL_Renderer *r, int x, int y, int w, int h,
                        uint8_t cr, uint8_t cg, uint8_t cb) {
    SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
    SDL_Rect rc = { x, y, w, h };
    SDL_RenderDrawRect(r, &rc);
}

int main(void) {
    SamplerState st;
    memset(&st, 0, sizeof(st));
    st.bpm = 92.0f;
    st.swing = 56.0f;
    st.sp1200_mode = 1;
    st.master_vol = 0.85f;
    st.sel_pad = 0;

    if (audio_init(&st) != 0) {
        fprintf(stderr, "Audio init failed (continuing without sound)\n");
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init error: %s\n", SDL_GetError());
        audio_shutdown(&st);
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow("SL510 Sampler OS",
                                       SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED,
                                       1366, 768,
                                       SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow error: %s\n", SDL_GetError());
        SDL_Quit();
        audio_shutdown(&st);
        return 1;
    }

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    SDL_RenderSetLogicalSize(ren, 1366, 768);
    SDL_ShowCursor(SDL_DISABLE);

    const SDL_Keycode pad_keys[NUM_PADS] = {
        SDLK_1, SDLK_2, SDLK_3, SDLK_4,
        SDLK_q, SDLK_w, SDLK_e, SDLK_r,
        SDLK_a, SDLK_s, SDLK_d, SDLK_f,
        SDLK_z, SDLK_x, SDLK_c, SDLK_v
    };

    int running = 1;
    while (running) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = 0;
            } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
                SDL_Keycode k = ev.key.keysym.sym;
                SDL_Keymod mod = ev.key.keysym.mod;

                if (k == SDLK_q && (mod & KMOD_CTRL)) {
                    running = 0;
                    break;
                }

                for (int i = 0; i < NUM_PADS; i++) {
                    if (k == pad_keys[i]) {
                        st.sel_pad = i;
                        audio_trigger_pad(&st, i, 1.0f);
                        break;
                    }
                }

                if (k == SDLK_SPACE) {
                    st.playing = !st.playing;
                    if (!st.playing) st.step = 0;
                } else if (k == SDLK_g) {
                    st.sp1200_mode = !st.sp1200_mode;
                } else if (k == SDLK_MINUS && st.bpm > 40.0f) {
                    st.bpm -= 1.0f;
                } else if (k == SDLK_EQUALS && st.bpm < 220.0f) {
                    st.bpm += 1.0f;
                } else if (k == SDLK_LEFTBRACKET && st.swing > 50.0f) {
                    st.swing -= 2.0f;
                } else if (k == SDLK_RIGHTBRACKET && st.swing < 74.0f) {
                    st.swing += 2.0f;
                } else if (k == SDLK_COMMA && st.pads[st.sel_pad].pitch > -24.0f) {
                    st.pads[st.sel_pad].pitch -= 1.0f;
                } else if (k == SDLK_PERIOD && st.pads[st.sel_pad].pitch < 24.0f) {
                    st.pads[st.sel_pad].pitch += 1.0f;
                } else if (k == SDLK_LEFT || k == SDLK_h) {
                    st.cursor_step = (st.cursor_step + NUM_STEPS - 1) % NUM_STEPS;
                } else if (k == SDLK_RIGHT || k == SDLK_l) {
                    st.cursor_step = (st.cursor_step + 1) % NUM_STEPS;
                } else if (k == SDLK_UP || k == SDLK_k) {
                    st.sel_pad = (st.sel_pad + NUM_PADS - 1) % NUM_PADS;
                } else if (k == SDLK_DOWN || k == SDLK_j) {
                    st.sel_pad = (st.sel_pad + 1) % NUM_PADS;
                } else if (k == SDLK_RETURN) {
                    st.seq[st.sel_pad][st.cursor_step] ^= 1;
                }
            }
        }

        /* Background chassis */
        draw_rect(ren, 0, 0, 1366, 768, 22, 24, 27, 255);

        /* Top bar: Orange LCD + SP-1200 LED + VU Meter */
        draw_rect(ren, 16, 16, 1334, 110, 32, 35, 39, 255);
        draw_border(ren, 16, 16, 1334, 110, 62, 66, 72);

        /* Orange backlit LCD */
        draw_rect(ren, 34, 30, 380, 82, 224, 132, 34, 255);
        draw_border(ren, 34, 30, 380, 82, 90, 48, 12);
        /* BPM bar indicator inside LCD */
        int bpm_w = (int)(((st.bpm - 40.0f) / 180.0f) * 340.0f);
        draw_rect(ren, 54, 48, 340, 18, 145, 78, 18, 255);
        draw_rect(ren, 54, 48, bpm_w, 18, 28, 18, 8, 255);
        /* Swing bar indicator inside LCD */
        int sw_w = (int)(((st.swing - 50.0f) / 24.0f) * 340.0f);
        draw_rect(ren, 54, 78, 340, 14, 145, 78, 18, 255);
        draw_rect(ren, 54, 78, sw_w, 14, 28, 18, 8, 255);

        /* SP-1200 Mode LED panel */
        draw_rect(ren, 438, 30, 240, 82, 42, 45, 50, 255);
        draw_border(ren, 438, 30, 240, 82, 74, 78, 84);
        if (st.sp1200_mode) draw_rect(ren, 460, 56, 36, 30, 235, 92, 28, 255);
        else draw_rect(ren, 460, 56, 36, 30, 68, 42, 36, 255);

        /* Play status LED */
        if (st.playing) draw_rect(ren, 520, 56, 36, 30, 62, 210, 96, 255);
        else draw_rect(ren, 520, 56, 36, 30, 48, 66, 52, 255);

        /* Horizontal VU Meter */
        draw_rect(ren, 702, 30, 630, 82, 18, 20, 22, 255);
        draw_border(ren, 702, 30, 630, 82, 68, 72, 78);
        int segs = 24;
        int lit = (int)(st.peak_meter * (float)segs);
        for (int i = 0; i < segs; i++) {
            uint8_t cr = 46, cg = 50, cb = 54;
            if (i < lit) {
                if (i < 15) { cr = 54; cg = 205; cb = 92; }
                else if (i < 20) { cr = 232; cg = 186; cb = 44; }
                else { cr = 228; cg = 62; cb = 52; }
            }
            draw_rect(ren, 720 + i * 25, 48, 19, 46, cr, cg, cb, 255);
        }

        /* Left panel: FL Studio 9 Channel Rack (8 visible rows) */
        draw_rect(ren, 16, 144, 780, 540, 30, 33, 37, 255);
        draw_border(ren, 16, 144, 780, 540, 62, 66, 72);
        int bank_start = (st.sel_pad / 8) * 8;
        for (int row = 0; row < 8; row++) {
            int p = bank_start + row;
            int ry = 166 + row * 62;
            if (p == st.sel_pad) draw_rect(ren, 28, ry - 4, 756, 56, 44, 52, 60, 255);
            draw_rect(ren, 34, ry + 6, 86, 36, (p == st.sel_pad) ? 224 : 52,
                      (p == st.sel_pad) ? 132 : 56, (p == st.sel_pad) ? 34 : 62, 255);

            for (int s = 0; s < NUM_STEPS; s++) {
                int sx = 138 + s * 40;
                int grp = (s / 4) % 2;
                uint8_t cr = grp ? 58 : 74;
                uint8_t cg = grp ? 62 : 78;
                uint8_t cb = grp ? 68 : 84;
                if (st.seq[p][s]) { cr = 224; cg = 132; cb = 34; }
                if (st.playing && s == st.step) { cr = 72; cg = 212; cb = 104; }
                draw_rect(ren, sx, ry + 4, 34, 40, cr, cg, cb, 255);
                if (p == st.sel_pad && s == st.cursor_step) {
                    draw_border(ren, sx - 2, ry + 2, 38, 44, 92, 210, 240);
                }
            }
        }

        /* Right panel: Akai MPC 4x4 Pad Matrix */
        draw_rect(ren, 814, 144, 536, 376, 30, 33, 37, 255);
        draw_border(ren, 814, 144, 536, 376, 62, 66, 72);
        for (int i = 0; i < NUM_PADS; i++) {
            int col = i % 4;
            int row = 3 - (i / 4);
            int px = 832 + col * 127;
            int py = 160 + row * 88;
            uint8_t cr = 54, cg = 58, cb = 64;
            if (st.pads[i].hit_flash > 0) {
                cr = 236; cg = 148; cb = 44;
                st.pads[i].hit_flash--;
            } else if (i == st.sel_pad) {
                cr = 86; cg = 94; cb = 104;
            }
            draw_rect(ren, px, py, 118, 78, cr, cg, cb, 255);
            draw_border(ren, px, py, 118, 78, (i == st.sel_pad) ? 224 : 88,
                        (i == st.sel_pad) ? 132 : 92, (i == st.sel_pad) ? 34 : 98);
        }

        /* Waveform display below pads */
        draw_rect(ren, 814, 536, 536, 148, 16, 18, 20, 255);
        draw_border(ren, 814, 536, 536, 148, 62, 66, 72);
        Pad *sp = &st.pads[st.sel_pad];
        if (sp->data && sp->len > 0) {
            SDL_SetRenderDrawColor(ren, 224, 142, 42, 255);
            int mid_y = 610;
            for (int x = 0; x < 516; x++) {
                size_t idx = (size_t)(((double)x / 516.0) * (double)sp->len);
                int h = (int)(sp->data[idx] * 60.0f);
                SDL_RenderDrawLine(ren, 824 + x, mid_y - h, 824 + x, mid_y + h);
            }
        }

        /* Bottom F1-F8 hardware strip */
        for (int i = 0; i < 8; i++) {
            draw_rect(ren, 16 + i * 168, 700, 158, 52, 38, 42, 46, 255);
            draw_border(ren, 16 + i * 168, 700, 158, 52, 74, 78, 84);
        }

        SDL_RenderPresent(ren);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    audio_shutdown(&st);
    return 0;
}
