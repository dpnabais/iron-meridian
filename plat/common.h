#ifndef PLAT_COMMON_H
#define PLAT_COMMON_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_SPACE, K_ENTER, K_ESC, K_TAB, K_SHIFT, K_CTRL, K_0 = 10, K_A = 20, K_F11 = 47, K_MB1 = 56, K_MB2 = 57 };
#define FBW 640
#define FBH 360
#define RATE 22050
#define SAVE_MAGIC 0x4D455249
static uint8_t g_held[64], g_hit[64];
static int g_mx, g_my, g_wheel, g_quit;
static inline void key_ev(int k, int down) {
    if (k < 0 || k > 58) return;
    if (down) { if (!g_held[k]) g_hit[k] = 1; g_held[k] = 1; } else g_held[k] = 0;
}
static inline void keys_clear(void) { memset(g_held, 0, sizeof g_held); }
static inline void fill_input(int32_t *k, size_t n) {
    if (n < 64) return;
    for (int i = 0; i < 60; i++) k[i] = (g_held[i] ? 1 : 0) | (g_hit[i] ? 2 : 0);
    k[60] = g_mx; k[61] = g_my; k[62] = g_wheel;
    memset(g_hit, 0, sizeof g_hit); g_wheel = 0;
}
/* Letterboxed placement of the 640x360 frame inside a W x H window. */
static inline void fit(int W, int H, int *x, int *y, int *w, int *h) {
    int a = W, b = (int)((int64_t)W * FBH / FBW);
    if (b > H) { b = H; a = (int)((int64_t)H * FBW / FBH); }
    if (a < 1) a = 1;
    if (b < 1) b = 1;
    *w = a; *h = b; *x = (W - a) / 2; *y = (H - b) / 2;
}
static inline void set_mouse(int px, int py, int W, int H) {
    int x, y, w, h; fit(W, H, &x, &y, &w, &h);
    int mx = (int)((int64_t)(px - x) * FBW / w), my = (int)((int64_t)(py - y) * FBH / h);
    g_mx = mx < 0 ? 0 : mx > FBW - 1 ? FBW - 1 : mx;
    g_my = my < 0 ? 0 : my > FBH - 1 ? FBH - 1 : my;
}
/* Outside the window the pointer must not trigger edge scrolling. */
static inline void mouse_out(void) {
    if (g_mx < 4) g_mx = 4;
    if (g_mx > FBW - 5) g_mx = FBW - 5;
    if (g_my < 4) g_my = 4;
    if (g_my > FBH - 5) g_my = FBH - 5;
}
static int g_frames, g_maxf = -1;
/* Smoke tests: IRON_FRAMES=n closes the game after n frames. */
static inline int frame_cap(void) {
    if (g_maxf < 0) { const char *s = getenv("IRON_FRAMES"); g_maxf = s ? atoi(s) : 0; }
    return g_maxf > 0 && ++g_frames > g_maxf;
}
/* Audio ring shared with a device callback: single producer, single consumer. */
#define RING 8192
static int16_t g_ring[RING];
static unsigned g_rd, g_wr;
static inline unsigned ring_fill(void) { return __atomic_load_n(&g_wr, __ATOMIC_ACQUIRE) - __atomic_load_n(&g_rd, __ATOMIC_ACQUIRE); }
static inline void ring_push(const int16_t *p, size_t n) {
    unsigned w = g_wr, room = RING - ring_fill();
    if (n > room) n = room;
    for (size_t i = 0; i < n; i++) g_ring[(w + i) & (RING - 1)] = p[i];
    __atomic_store_n(&g_wr, w + (unsigned)n, __ATOMIC_RELEASE);
}
static inline void ring_pull(int16_t *o, size_t n) {
    unsigned r = g_rd, have = ring_fill();
    for (size_t i = 0; i < n; i++) o[i] = i < have ? g_ring[(r + i) & (RING - 1)] : 0;
    __atomic_store_n(&g_rd, r + (unsigned)(n < have ? n : have), __ATOMIC_RELEASE);
}
static int save_file(const char *path, const int32_t *d, size_t n) {
    char tmp[2100]; snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb"); if (!f) return 0;
    int32_t h[2] = { SAVE_MAGIC, (int32_t)n };
    int ok = fwrite(h, 4, 2, f) == 2 && fwrite(d, 4, n, f) == n;
    if (fclose(f)) ok = 0;
    if (!ok) { remove(tmp); return 0; }
#ifdef _WIN32
    remove(path);
#endif
    return rename(tmp, path) == 0;
}
static int load_file(const char *path, int32_t *d, size_t cap) {
    FILE *f = fopen(path, "rb"); if (!f) return 0;
    int32_t h[2]; int r = 0;
    if (fread(h, 4, 2, f) == 2 && h[0] == SAVE_MAGIC && h[1] > 0 && (size_t)h[1] <= cap && fread(d, 4, h[1], f) == (size_t)h[1]) r = h[1];
    fclose(f); return r;
}
#endif
