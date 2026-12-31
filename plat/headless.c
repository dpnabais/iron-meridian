/* Windowless backend for automated playtests. IRON_BOT=1 plays, IRON_FRAMES caps the run,
   IRON_SHOTS="12,300" dumps those frames, IRON_SHOT_EVERY=N dumps regularly, IRON_OUT is the folder,
   IRON_SCRIPT is a text file of "frame op args" lines (m x y / c / r / k code). */
#include "common.h"
static int g_frame, g_max = 600, g_every, g_audio = 1;
static const char *g_out = "."; static char g_shots[512];
typedef struct { int f; char op; int a, b; } Ev; static Ev g_ev[2048]; static int g_nev;
static FILE *g_wav; static long g_samples; static int g_peak;
int plat_open(int w, int h) {
    const char *s; (void)w; (void)h;
    if ((s = getenv("IRON_FRAMES"))) g_max = atoi(s);
    if ((s = getenv("IRON_SHOT_EVERY"))) g_every = atoi(s);
    if ((s = getenv("IRON_OUT"))) g_out = s;
    if ((s = getenv("IRON_SHOTS"))) snprintf(g_shots, sizeof g_shots, ",%s,", s);
    if ((s = getenv("IRON_PCM"))) g_wav = fopen(s, "wb");
    if ((s = getenv("IRON_SCRIPT"))) { FILE *f = fopen(s, "r"); char l[128];
        while (f && fgets(l, sizeof l, f) && g_nev < 2048) { Ev e = {0}; if (sscanf(l, "%d %c %d %d", &e.f, &e.op, &e.a, &e.b) >= 2) g_ev[g_nev++] = e; }
        if (f) fclose(f); }
    return 0;
}
int plat_poll(int32_t *k, size_t n) {
    g_frame++;
    keys_clear();
    for (int i = 0; i < g_nev; i++) if (g_ev[i].f == g_frame) {
        if (g_ev[i].op == 'm') { g_mx = g_ev[i].a; g_my = g_ev[i].b; }
        if (g_ev[i].op == 'c') { g_mx = g_ev[i].a; g_my = g_ev[i].b; key_ev(K_MB1, 1); }
        if (g_ev[i].op == 'r') { g_mx = g_ev[i].a; g_my = g_ev[i].b; key_ev(K_MB2, 1); }
        if (g_ev[i].op == 'k') key_ev(g_ev[i].a, 1);
    }
    fill_input(k, n);
    if (g_frame > g_max) { if (g_wav) fclose(g_wav); fprintf(stderr, "end frame=%d samples=%ld peak=%d\n", g_frame, g_samples, g_peak); return 1; }
    return 0;
}
void plat_present(const uint32_t *p) {
    char t[24]; snprintf(t, sizeof t, ",%d,", g_frame);
    if (!((g_every && g_frame % g_every == 0) || (g_shots[0] && strstr(g_shots, t)))) return;
    char path[1024]; snprintf(path, sizeof path, "%s/f%06d.ppm", g_out, g_frame);
    FILE *f = fopen(path, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", FBW, FBH);
    for (int i = 0; i < FBW * FBH; i++) { uint8_t c[3] = { p[i] >> 16, p[i] >> 8, p[i] }; fwrite(c, 1, 3, f); }
    fclose(f);
}
int plat_audio_need(void) { return g_audio ? 368 : 0; }
void plat_audio_push(const int16_t *p, size_t n) {
    for (size_t i = 0; i < n; i++) { int a = abs(p[i]); if (a > g_peak) g_peak = a; }
    g_samples += (long)n; if (g_wav) fwrite(p, 2, n, g_wav);
}
uint32_t plat_seed(void) { const char *s = getenv("IRON_SEED"); return s ? (uint32_t)atoi(s) : 7; }
void plat_toggle_full(void) {}
int plat_save(const int32_t *d, size_t n) { const char *s = getenv("IRON_SAVE"); return s ? save_file(s, d, n) : 1; }
int plat_load(int32_t *d, size_t n) { const char *s = getenv("IRON_SAVE"); return s ? load_file(s, d, n) : 0; }
int plat_bot(void) { const char *s = getenv("IRON_BOT"); return s ? atoi(s) : 0; }
void plat_note(int t, int a, int b) { if (getenv("IRON_LOG")) fprintf(stderr, "note f=%d t=%d a=%d b=%d\n", g_frame, t, a, b); }
