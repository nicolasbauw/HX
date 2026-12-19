#include "cvid.h"
typedef unsigned char BYTE;
typedef unsigned long DWORD;
__declspec(dllimport) void *__stdcall GetProcessHeap(void);
__declspec(dllimport) void *__stdcall HeapAlloc(void *, DWORD, DWORD);
__declspec(dllimport) int __stdcall HeapFree(void *, DWORD, void *);

#define MAX_STRIPS 32
typedef struct { BYTE px[4][3]; } cvid_cb;                 /* the 2x2 pixels of an entry, BGR */
typedef struct { cvid_cb v1[256], v4[256]; } cvid_strip;
struct cvid_ctx {
    int w, h, stride, ph;
    BYTE *fb;                                              /* top-down BGR, kept between frames */
    cvid_strip strips[MAX_STRIPS];
};

static unsigned rb16(const BYTE *p) { return (unsigned)p[0] << 8 | p[1]; }
static unsigned long rb32(const BYTE *p) { return (unsigned long)p[0] << 24 | (unsigned long)p[1] << 16 | (unsigned long)p[2] << 8 | p[3]; }
static BYTE clip(int v) { return v < 0 ? 0 : v > 255 ? 255 : (BYTE)v; }

cvid_ctx *cvid_open(int width, int height) {
    cvid_ctx *c;
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096) return 0;
    c = HeapAlloc(GetProcessHeap(), 8, sizeof(*c));
    if (!c) return 0;
    c->w = width; c->h = height;
    c->stride = ((width + 3) & ~3) * 3;
    c->ph = (height + 3) & ~3;
    c->fb = HeapAlloc(GetProcessHeap(), 8, (DWORD)c->stride * c->ph);
    if (!c->fb) { HeapFree(GetProcessHeap(), 0, c); return 0; }
    return c;
}
void cvid_close(cvid_ctx *c) { if (c) { HeapFree(GetProcessHeap(), 0, c->fb); HeapFree(GetProcessHeap(), 0, c); } }

/* chunk 0x20..0x27: codebook; bit 0x01 of the high byte: update (32-bit flag words), 0x04: monochrome */
static int codebook(cvid_cb *cb, unsigned id, const BYTE *d, const BYTE *end) {
    unsigned long flag = 0, mask = 0;
    int i, j, mono = (id & 0x0400) != 0, upd = (id & 0x0100) != 0;
    for (i = 0; i < 256; i++) {
        if (upd) {
            if (!(mask >>= 1)) {
                if (d + 4 > end) break;
                flag = rb32(d); d += 4; mask = 0x80000000UL;
            }
            if (!(flag & mask)) continue;
        }
        if (d + (mono ? 4 : 6) > end) break;
        if (mono) {
            for (j = 0; j < 4; j++) { cb[i].px[j][0] = cb[i].px[j][1] = cb[i].px[j][2] = d[j]; }
            d += 4;
        } else {
            int u = (signed char)d[4], v = (signed char)d[5];
            for (j = 0; j < 4; j++) {
                int y = d[j];
                cb[i].px[j][2] = clip(y + v * 2);              /* R */
                cb[i].px[j][1] = clip(y - (u >> 1) - v);       /* G */
                cb[i].px[j][0] = clip(y + u * 2);              /* B */
            }
            d += 6;
        }
    }
    return 0;
}

static void put2(cvid_ctx *c, int x, int y, const cvid_cb *e, int ox, int oy, int whole) {
    /* whole: the entry's 4 pixels are each repeated 2x2 (V1); else they are the pixels of a 2x2 quadrant (V4) */
    int k, j, q;
    BYTE *base = c->fb + (long)(y + oy) * c->stride + (x + ox) * 3;
    if (!whole) {
        for (k = 0; k < 2; k++)
            for (j = 0; j < 2; j++)
                for (q = 0; q < 3; q++) base[k * c->stride + j * 3 + q] = e->px[k * 2 + j][q];
    }
}

static int vectors(cvid_ctx *c, cvid_strip *s, unsigned id, const BYTE *d, const BYTE *end, int y1, int y2) {
    unsigned long flag = 0, mask = 0;
    int x, y, i, k, j, q;
    for (y = y1; y < y2; y += 4) {
        for (x = 0; x < c->stride / 3; x += 4) {
            if ((id & 0x0100) && !(mask >>= 1)) {
                if (d + 4 > end) return 0;
                flag = rb32(d); d += 4; mask = 0x80000000UL;
            }
            if (!(id & 0x0100) || (flag & mask)) {
                if (!(id & 0x0200) && !(mask >>= 1)) {
                    if (d + 4 > end) return 0;
                    flag = rb32(d); d += 4; mask = 0x80000000UL;
                }
                if ((id & 0x0200) || (~flag & mask)) {        /* V1: one entry, each of its pixels 2x2 */
                    const cvid_cb *e;
                    if (d + 1 > end) return 0;
                    e = &s->v1[*d++];
                    for (i = 0; i < 4; i++)
                        for (k = 0; k < 2; k++)
                            for (j = 0; j < 2; j++)
                                for (q = 0; q < 3; q++)
                                    c->fb[(long)(y + (i >> 1) * 2 + k) * c->stride + (x + (i & 1) * 2 + j) * 3 + q] = e->px[i][q];
                } else {                                      /* V4: four entries, one per 2x2 quadrant */
                    if (d + 4 > end) return 0;
                    for (i = 0; i < 4; i++) put2(c, x, y, &s->v4[*d++], (i & 1) * 2, (i >> 1) * 2, 0);
                }
            }
        }
    }
    return 0;
}

const unsigned char *cvid_decode(cvid_ctx *c, const unsigned char *data, unsigned size, int *stride) {
    const BYTE *d = data, *end = data + size;
    unsigned flags, nstrips, i;
    int y0 = 0;
    if (size < 10) return 0;
    flags = d[0];
    nstrips = rb16(d + 8);
    if (nstrips > MAX_STRIPS) nstrips = MAX_STRIPS;
    d += 10;
    for (i = 0; i < nstrips; i++) {
        unsigned ssize;
        const BYTE *sd, *send;
        int y2;
        if (d + 12 > end) break;
        ssize = rb16(d + 2);
        y2 = y0 + (int)rb16(d + 8);
        if (ssize < 12) return 0;
        sd = d + 12;
        send = d + ssize > end ? end : d + ssize;
        if (i > 0 && !(flags & 1)) {
            int k;
            for (k = 0; k < (int)sizeof(cvid_strip); k++) ((BYTE *)&c->strips[i])[k] = ((BYTE *)&c->strips[i - 1])[k];
        }
        while (sd + 4 <= send) {
            unsigned id = rb16(sd);
            unsigned csz = rb16(sd + 2);
            const BYTE *body, *cend;
            if (csz < 4) break;
            body = sd + 4;
            cend = sd + csz > send ? send : sd + csz;
            switch (id) {
            case 0x2000: case 0x2100: case 0x2400: case 0x2500: codebook(c->strips[i].v4, id, body, cend); break;
            case 0x2200: case 0x2300: case 0x2600: case 0x2700: codebook(c->strips[i].v1, id, body, cend); break;
            case 0x3000: case 0x3100: case 0x3200: vectors(c, &c->strips[i], id, body, cend, y0, y2 > c->ph ? c->ph : y2); break;
            default: break;
            }
            sd += csz;
        }
        d += ssize;
        y0 = y2;
    }
    *stride = c->stride;
    return c->fb;
}

const unsigned char *cvid_picture(cvid_ctx *c, int *stride) { *stride = c->stride; return c->fb; }
