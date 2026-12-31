/* Linux: X11 window (works under XWayland) and ALSA audio, both opened at run time. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include "common.h"
#define XF(F) F(XOpenDisplay) F(XCreateSimpleWindow) F(XStoreName) F(XSelectInput) F(XMapWindow) F(XInternAtom) F(XSetWMProtocols) \
    F(XCreateGC) F(XPending) F(XNextEvent) F(XLookupKeysym) F(XQueryPointer) F(XCreateImage) F(XPutImage) F(XSendEvent) F(XFlush) F(XFree) F(XSetWMNormalHints) F(XCloseDisplay)
#define DECL(n) static __typeof__(n) *p##n;
XF(DECL)
static int (*pXkbSetDetectableAutoRepeat)(Display *, int, int *);
static Display *dpy; static Window win; static GC gc; static XImage *img; static uint32_t *buf; static int ww, wh, focus = 1; static Atom wm_del;
static struct timespec next_t;
static void *pcm; static int (*a_open)(void **, const char *, int, int); static int (*a_params)(void *, int, int, unsigned, unsigned, int, unsigned);
static long (*a_avail)(void *); static long (*a_write)(void *, const void *, unsigned long); static int (*a_recover)(void *, int, int);

static void die(const char *m) { fprintf(stderr, "Iron Meridian: %s\n", m); exit(1); }
static int map_key(KeySym s) {
    switch (s) {
        case XK_Up: return K_UP; case XK_Down: return K_DOWN; case XK_Left: return K_LEFT; case XK_Right: return K_RIGHT;
        case XK_space: return K_SPACE; case XK_Return: case XK_KP_Enter: return K_ENTER; case XK_Escape: return K_ESC; case XK_Tab: return K_TAB;
        case XK_Shift_L: case XK_Shift_R: return K_SHIFT; case XK_Control_L: case XK_Control_R: return K_CTRL; case XK_F11: return K_F11;
    }
    if (s >= XK_0 && s <= XK_9) return K_0 + (int)(s - XK_0);
    if (s >= XK_a && s <= XK_z) return K_A + (int)(s - XK_a);
    return -1;
}
static void resize(int w, int h) {
    if (w == ww && h == wh && img) return;
    ww = w; wh = h;
    if (img) { img->data = NULL; pXFree(img); }
    free(buf); buf = calloc((size_t)w * h, 4); if (!buf) die("out of memory");
    int s = DefaultScreen(dpy);
    img = pXCreateImage(dpy, DefaultVisual(dpy, s), DefaultDepth(dpy, s), ZPixmap, 0, (char *)buf, w, h, 32, w * 4);
    if (!img || img->bits_per_pixel != 32) die("this display is not 24/32-bit colour");
}
static void audio_open(void) {
    void *l = dlopen("libasound.so.2", RTLD_NOW); if (!l) return;
    a_open = dlsym(l, "snd_pcm_open"); a_params = dlsym(l, "snd_pcm_set_params"); a_avail = dlsym(l, "snd_pcm_avail_update");
    a_write = dlsym(l, "snd_pcm_writei"); a_recover = dlsym(l, "snd_pcm_recover");
    if (!a_open || !a_params || !a_avail || !a_write || !a_recover) return;
    if (a_open(&pcm, "default", 0, 1) < 0) { pcm = NULL; return; }
    if (a_params(pcm, 2, 3, 1, RATE, 1, 90000) < 0) pcm = NULL;
}
int plat_open(int w, int h) {
    void *l = dlopen("libX11.so.6", RTLD_NOW | RTLD_GLOBAL); if (!l) die("libX11.so.6 is missing; install your distribution's libx11 package");
#define LOAD(n) if (!(p##n = dlsym(l, #n))) die("libX11 lacks " #n);
    XF(LOAD)
    pXkbSetDetectableAutoRepeat = dlsym(l, "XkbSetDetectableAutoRepeat");
    dpy = pXOpenDisplay(NULL); if (!dpy) die("cannot open the display (is DISPLAY set?)");
    int s = DefaultScreen(dpy), k = 1;
    while ((k + 1) * w <= DisplayWidth(dpy, s) && (k + 1) * h + 80 <= DisplayHeight(dpy, s)) k++;
    win = pXCreateSimpleWindow(dpy, RootWindow(dpy, s), 0, 0, w * k, h * k, 0, 0, BlackPixel(dpy, s));
    pXStoreName(dpy, win, "Iron Meridian");
    XSizeHints sh; memset(&sh, 0, sizeof sh); sh.flags = PMinSize; sh.min_width = w; sh.min_height = h; pXSetWMNormalHints(dpy, win, &sh);
    pXSelectInput(dpy, win, KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | StructureNotifyMask | FocusChangeMask | ExposureMask);
    wm_del = pXInternAtom(dpy, "WM_DELETE_WINDOW", False); pXSetWMProtocols(dpy, win, &wm_del, 1);
    if (pXkbSetDetectableAutoRepeat) pXkbSetDetectableAutoRepeat(dpy, True, NULL);
    gc = pXCreateGC(dpy, win, 0, NULL); pXMapWindow(dpy, win); resize(w * k, h * k);
    audio_open(); clock_gettime(CLOCK_MONOTONIC, &next_t);
    return 0;
}
void plat_toggle_full(void) {
    XEvent e; memset(&e, 0, sizeof e);
    e.xclient.type = ClientMessage; e.xclient.window = win; e.xclient.format = 32; e.xclient.message_type = pXInternAtom(dpy, "_NET_WM_STATE", False);
    e.xclient.data.l[0] = 2; e.xclient.data.l[1] = (long)pXInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False); e.xclient.data.l[3] = 1;
    pXSendEvent(dpy, DefaultRootWindow(dpy), False, SubstructureNotifyMask | SubstructureRedirectMask, &e);
}
int plat_poll(int32_t *k, size_t n) {
    while (pXPending(dpy)) {
        XEvent e; pXNextEvent(dpy, &e);
        switch (e.type) {
            case KeyPress: { int c = map_key(pXLookupKeysym(&e.xkey, 0)); if (c >= 0) key_ev(c, 1); break; }
            case KeyRelease: key_ev(map_key(pXLookupKeysym(&e.xkey, 0)), 0); break;
            case ButtonPress:
                if (e.xbutton.button == 1) key_ev(K_MB1, 1);
                if (e.xbutton.button == 3) key_ev(K_MB2, 1);
                if (e.xbutton.button == 4) g_wheel = 1;
                if (e.xbutton.button == 5) g_wheel = -1;
                break;
            case ButtonRelease:
                if (e.xbutton.button == 1) key_ev(K_MB1, 0);
                if (e.xbutton.button == 3) key_ev(K_MB2, 0);
                break;
            case ConfigureNotify: if (e.xconfigure.width > 0 && e.xconfigure.height > 0) resize(e.xconfigure.width, e.xconfigure.height); break;
            case FocusIn: focus = 1; break;
            case FocusOut: focus = 0; keys_clear(); break;
            case ClientMessage: if ((Atom)e.xclient.data.l[0] == wm_del) g_quit = 1; break;
        }
    }
    Window a, b; int rx, ry, x, y; unsigned m;
    if (pXQueryPointer(dpy, win, &a, &b, &rx, &ry, &x, &y, &m)) {
        set_mouse(x, y, ww, wh);
        if (!focus || x < 0 || y < 0 || x >= ww || y >= wh) mouse_out();
    }
    fill_input(k, n);
    struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now);
    next_t.tv_nsec += 16666667; if (next_t.tv_nsec >= 1000000000) { next_t.tv_nsec -= 1000000000; next_t.tv_sec++; }
    int64_t d = (int64_t)(next_t.tv_sec - now.tv_sec) * 1000000000 + (next_t.tv_nsec - now.tv_nsec);
    if (d < -100000000) next_t = now;
    else if (d > 0) { struct timespec s = { d / 1000000000, d % 1000000000 }; nanosleep(&s, NULL); }
    return g_quit || frame_cap();
}
void plat_present(const uint32_t *p) {
    int x, y, w, h; fit(ww, wh, &x, &y, &w, &h);
    for (int j = 0; j < h; j++) {
        uint32_t *o = buf + (size_t)(y + j) * ww + x; const uint32_t *s = p + (int64_t)j * FBH / h * FBW;
        if (j && (int64_t)j * FBH / h == (int64_t)(j - 1) * FBH / h) { memcpy(o, o - ww, (size_t)w * 4); continue; }
        uint32_t fx = 0, st = (uint32_t)(((uint64_t)FBW << 16) / w);
        for (int i = 0; i < w; i++, fx += st) o[i] = s[fx >> 16];
    }
    pXPutImage(dpy, win, gc, img, 0, 0, 0, 0, ww, wh); pXFlush(dpy);
}
int plat_audio_need(void) {
    if (!pcm) return 0;
    long n = a_avail(pcm);
    if (n < 0) { if (a_recover(pcm, (int)n, 1) < 0) pcm = NULL; return 0; }
    return n > 1600 ? 1600 : n < 64 ? 0 : (int)n;
}
void plat_audio_push(const int16_t *p, size_t n) {
    if (!pcm) return;
    long r = a_write(pcm, p, n);
    if (r < 0 && r != -EAGAIN && a_recover(pcm, (int)r, 1) < 0) pcm = NULL;
}
uint32_t plat_seed(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return (uint32_t)t.tv_nsec ^ (uint32_t)t.tv_sec; }
static const char *save_path(void) {
    static char b[1200]; const char *x = getenv("XDG_DATA_HOME"), *h = getenv("HOME");
    if (x && *x) snprintf(b, sizeof b - 40, "%s", x);
    else { snprintf(b, sizeof b - 40, "%s/.local", h ? h : "."); mkdir(b, 0755); strcat(b, "/share"); }
    mkdir(b, 0755); strcat(b, "/iron-meridian"); mkdir(b, 0755); strcat(b, "/save.dat"); return b;
}
int plat_save(const int32_t *d, size_t n) { return getenv("IRON_BOT") ? 1 : save_file(save_path(), d, n); }
int plat_load(int32_t *d, size_t n) { return load_file(save_path(), d, n); }
int plat_bot(void) { const char *s = getenv("IRON_BOT"); return s ? atoi(s) : 0; }
void plat_note(int t, int a, int b) { if (getenv("IRON_LOG")) fprintf(stderr, "note t=%d a=%d b=%d\n", t, a, b); }
