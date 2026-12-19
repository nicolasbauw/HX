/* AVIFIL32.DLL of HX's fork: reading AVI files (RIFF 'AVI ' with an index built by walking 'movi'). Streams give their
   format, their raw samples (AVIStreamRead) and, for video, decoded frames as DIBs (AVIStreamGetFrame): uncompressed
   (BI_RGB) and Cinepak. Writing, editing and the clipboard answer AVIERR_UNSUPPORTED (AVIFIL32.ASM). Freestanding C. */
#include "cvid.h"
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef int BOOL;
typedef long HRESULT;
typedef unsigned int UINT;
typedef void *HANDLE;
#define STDCALL __stdcall
#define NULL ((void *)0)

typedef struct { DWORD d1; WORD d2, d3; BYTE d4[8]; } GUID;

__declspec(dllimport) void *STDCALL GetProcessHeap(void);
__declspec(dllimport) void *STDCALL HeapAlloc(void *, DWORD, DWORD);
__declspec(dllimport) BOOL STDCALL HeapFree(void *, DWORD, void *);
__declspec(dllimport) HANDLE STDCALL CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
__declspec(dllimport) BOOL STDCALL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
__declspec(dllimport) DWORD STDCALL SetFilePointer(HANDLE, LONG, LONG *, DWORD);
__declspec(dllimport) DWORD STDCALL GetFileSize(HANDLE, DWORD *);
__declspec(dllimport) BOOL STDCALL CloseHandle(HANDLE);
__declspec(dllimport) int STDCALL WideCharToMultiByte(UINT, DWORD, const WORD *, int, char *, int, const char *, BOOL *);

void *memcpy(void *d, const void *s, unsigned n) { BYTE *a = d; const BYTE *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned n) { BYTE *a = d; while (n--) *a++ = (BYTE)c; return d; }
int _fltused = 1;

#define AVIERR_OK 0L
#define AVIERR_UNSUPPORTED ((HRESULT)0x80044065L)
#define AVIERR_BADFORMAT ((HRESULT)0x80044066L)
#define AVIERR_MEMORY ((HRESULT)0x80044067L)
#define AVIERR_BADPARAM ((HRESULT)0x8004406AL)
#define AVIERR_FILEREAD ((HRESULT)0x8004406DL)
#define AVIERR_FILEOPEN ((HRESULT)0x8004406FL)
#define AVIERR_NODATA ((HRESULT)0x80044073L)
#define AVIERR_BUFFERTOOSMALL ((HRESULT)0x80044074L)
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define FCC(a, b, c, d) ((DWORD)(a) | (DWORD)(b) << 8 | (DWORD)(c) << 16 | (DWORD)(d) << 24)
#define fccVIDS FCC('v', 'i', 'd', 's')
#define fccAUDS FCC('a', 'u', 'd', 's')
#define AVIIF_KEYFRAME 0x10

typedef struct { DWORD off, size, flags; } Chunk;
typedef struct AFile AFile;
typedef struct AStream AStream;

struct AStream {
    const void *vt;
    LONG ref;
    AFile *file;
    int index;
    BYTE strh[56];
    BYTE *fmt; DWORD fmtsize;
    Chunk *ck; DWORD nck, capck;                 /* the data chunks of the stream, in order */
    DWORD fccType;
};
struct AFile {
    const void *vt;
    LONG ref;
    HANDLE h;
    DWORD size;
    AStream *st[8]; int nst;
    DWORD avih[14];
};
typedef struct {
    const void *vt;
    LONG ref;
    AStream *s;
    BYTE *buf; DWORD bufsize;                    /* the DIB handed out */
    int bpp;                                     /* wanted bits per pixel of a decoded picture (16, 24 or 32) */
    cvid_ctx *cv; long cur;                      /* Cinepak decoder and the frame it holds (-1: none) */
    BYTE *raw; DWORD rawcap;
    DWORD host;                                  /* handle of the host's decoder (vcodec), 0: decoded here */
    DWORD *cum;                                  /* host: images decoded after each chunk */
    BYTE *hbuf;                                  /* host: the last picture, BGR top-down */
} GetFrame;

/* the video decoder of the host (Bare86, port 0E5h; FFmpeg's decoders): EBX = request, ECX = its size */
static DWORD vc(DWORD *req, DWORD words) {
    DWORD r;
    __asm__ volatile("outb %%al, $0xE5" : "=a"(r) : "a"(0), "b"(req), "c"(words * 4) : "memory");
    return r;
}

static void *halloc(DWORD n) { return HeapAlloc(GetProcessHeap(), 8, n ? n : 1); }
static void hfree(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }
static DWORD le32(const BYTE *p) { return p[0] | p[1] << 8 | p[2] << 16 | (DWORD)p[3] << 24; }
static WORD le16(const BYTE *p) { return (WORD)(p[0] | p[1] << 8); }

static int rd(HANDLE h, DWORD off, void *buf, DWORD n) {
    DWORD got = 0;
    if (SetFilePointer(h, (LONG)off, NULL, 0) == 0xFFFFFFFFUL) return 0;
    return ReadFile(h, buf, n, &got, NULL) && got == n;
}

/* ---- parsing ---- */

static int add_chunk(AStream *s, DWORD off, DWORD size) {
    if (s->nck == s->capck) {
        DWORD cap = s->capck ? s->capck * 2 : 256;
        Chunk *n = halloc(cap * sizeof(Chunk));
        if (!n) return 0;
        if (s->ck) { memcpy(n, s->ck, s->nck * sizeof(Chunk)); hfree(s->ck); }
        s->ck = n; s->capck = cap;
    }
    s->ck[s->nck].off = off; s->ck[s->nck].size = size; s->ck[s->nck].flags = AVIIF_KEYFRAME;
    s->nck++;
    return 1;
}

static const void *vt_stream[], *vt_file[];

static AStream *new_stream(AFile *f) {
    AStream *s;
    if (f->nst >= 8) return NULL;
    s = halloc(sizeof(AStream));
    if (!s) return NULL;
    s->vt = vt_stream; s->ref = 0; s->file = f; s->index = f->nst;
    f->st[f->nst++] = s;
    return s;
}

/* a list of chunks: header 'strl' (hdrl) or the data 'movi' */
static void parse_strl(AFile *f, DWORD pos, DWORD end) {
    AStream *s = new_stream(f);
    BYTE hdr[8];
    if (!s) return;
    while (pos + 8 <= end && rd(f->h, pos, hdr, 8)) {
        DWORD id = le32(hdr), sz = le32(hdr + 4);
        if (id == FCC('s', 't', 'r', 'h') && sz >= 56) { rd(f->h, pos + 8, s->strh, 56); s->fccType = le32(s->strh); }
        else if (id == FCC('s', 't', 'r', 'f') && sz && sz < 0x100000 && !s->fmt) {
            s->fmt = halloc(sz);
            if (s->fmt && rd(f->h, pos + 8, s->fmt, sz)) s->fmtsize = sz;
        }
        pos += 8 + sz + (sz & 1);
    }
}

static void walk_movi(AFile *f, DWORD pos, DWORD end) {
    BYTE hdr[12];
    while (pos + 8 <= end && rd(f->h, pos, hdr, 8)) {
        DWORD id = le32(hdr), sz = le32(hdr + 4);
        if (id == FCC('L', 'I', 'S', 'T')) {
            if (sz >= 4 && rd(f->h, pos + 8, hdr + 8, 4) && le32(hdr + 8) == FCC('r', 'e', 'c', ' ')) walk_movi(f, pos + 12, pos + 8 + sz);
        } else {
            int a = hdr[0], b = hdr[1];
            if (a >= '0' && a <= '9' && b >= '0' && b <= '9') {
                int n = (a - '0') * 10 + (b - '0');
                if (n < f->nst && f->st[n] && hdr[2] != 'p') add_chunk(f->st[n], pos + 8, sz);
            }
        }
        pos += 8 + sz + (sz & 1);
    }
}

static AFile *open_file(const char *path) {
    HANDLE h = CreateFileA(path, 0x80000000UL, 1, NULL, 3, 0, NULL);
    AFile *f;
    BYTE hdr[12];
    DWORD pos, end, i;
    if (h == (HANDLE)-1) return NULL;
    f = halloc(sizeof(AFile));
    if (!f) { CloseHandle(h); return NULL; }
    f->vt = vt_file; f->ref = 1; f->h = h; f->size = GetFileSize(h, NULL);
    if (!rd(h, 0, hdr, 12) || le32(hdr) != FCC('R', 'I', 'F', 'F') || le32(hdr + 8) != FCC('A', 'V', 'I', ' ')) goto bad;
    end = le32(hdr + 4) + 8;
    if (end > f->size || end < 12) end = f->size;
    for (pos = 12; pos + 8 <= end && rd(h, pos, hdr, 8);) {
        DWORD id = le32(hdr), sz = le32(hdr + 4);
        if (id == FCC('L', 'I', 'S', 'T') && sz >= 4) {
            BYTE ty[4];
            rd(h, pos + 8, ty, 4);
            if (le32(ty) == FCC('h', 'd', 'r', 'l')) {
                DWORD p = pos + 12, e = pos + 8 + sz;
                BYTE h2[12];
                while (p + 8 <= e && rd(h, p, h2, 8)) {
                    DWORD id2 = le32(h2), sz2 = le32(h2 + 4);
                    if (id2 == FCC('a', 'v', 'i', 'h') && sz2 >= 56) { BYTE t[56]; rd(h, p + 8, t, 56); for (i = 0; i < 14; i++) f->avih[i] = le32(t + i * 4); }
                    else if (id2 == FCC('L', 'I', 'S', 'T') && sz2 >= 4 && rd(h, p + 8, h2 + 8, 4) && le32(h2 + 8) == FCC('s', 't', 'r', 'l')) parse_strl(f, p + 12, p + 8 + sz2);
                    p += 8 + sz2 + (sz2 & 1);
                }
            } else if (le32(ty) == FCC('m', 'o', 'v', 'i')) walk_movi(f, pos + 12, pos + 8 + sz);
        } else if (id == FCC('i', 'd', 'x', '1') && sz >= 16 && sz < 0x4000000) {
            BYTE *ix = halloc(sz);
            if (ix && rd(h, pos + 8, ix, sz)) {
                DWORD cnt[8] = {0, 0, 0, 0, 0, 0, 0, 0};
                for (i = 0; i + 16 <= sz; i += 16) {
                    int a = ix[i], b = ix[i + 1];
                    if (a >= '0' && a <= '9' && b >= '0' && b <= '9') {
                        int n = (a - '0') * 10 + (b - '0');
                        if (n < f->nst && f->st[n] && ix[i + 2] != 'p' && cnt[n] < f->st[n]->nck) f->st[n]->ck[cnt[n]++].flags = le32(ix + i + 4);
                    }
                }
            }
            hfree(ix);
        }
        pos += 8 + sz + (sz & 1);
    }
    for (i = 0; i < (DWORD)f->nst; i++) if (!f->st[i]->fmt) goto bad;
    if (!f->nst) goto bad;
    return f;
bad:
    for (i = 0; i < (DWORD)f->nst; i++) { hfree(f->st[i]->fmt); hfree(f->st[i]->ck); hfree(f->st[i]); }
    CloseHandle(h); hfree(f);
    return NULL;
}

#ifdef AVITRACE
static void tr(const char *m) { DWORD rq[3]; DWORD n = 0; while (m[n]) n++; rq[0] = 9; rq[1] = (DWORD)m; rq[2] = n; vc(rq, 3); }
static void trn(const char *m, const char *path, LONG v) { char b[300]; int i = 0, j = 0; while (m[i] && i < 60) { b[i] = m[i]; i++; } while (path && path[j] && j < 200) { b[i++] = path[j++]; } b[i++] = ' '; { char d[12]; int k = 0; DWORD u = v < 0 ? (DWORD)-v : (DWORD)v; if (v < 0) b[i++] = '-'; do { d[k++] = (char)('0' + u % 10); u /= 10; } while (u); while (k) b[i++] = d[--k]; } b[i] = 0; tr(b); }
#else
#define tr(m)
#define trn(m, p, v)
#endif

/* ---- COM-style reference counting ---- */

static void file_free(AFile *f) {
    int i;
    for (i = 0; i < f->nst; i++) { hfree(f->st[i]->fmt); hfree(f->st[i]->ck); hfree(f->st[i]); }
    CloseHandle(f->h); hfree(f);
}
static AStream *as(void *p) { return p; }
static HRESULT STDCALL no_qi(void *i, const GUID *iid, void **out) { if (out) *out = NULL; return E_NOINTERFACE; }
static DWORD STDCALL f_addref(void *i) { return (DWORD)++((AFile *)i)->ref; }
static DWORD STDCALL f_release(void *i) {
    AFile *f = i; int k; DWORD r;
    if (f->ref > 0) f->ref--;
    r = (DWORD)f->ref;
    if (r == 0) { int open = 0; for (k = 0; k < f->nst; k++) if (f->st[k]->ref > 0) open = 1; if (!open) file_free(f); }
    return r;
}
static DWORD STDCALL s_addref(void *i) { AStream *s = as(i); s->file->ref++; return (DWORD)++s->ref; }
static DWORD STDCALL s_release(void *i) {
    AStream *s = as(i); AFile *f = s->file; int k, open = 0;
    if (s->ref > 0) s->ref--;
    if (f->ref > 0) f->ref--;
    if (f->ref == 0) { for (k = 0; k < f->nst; k++) if (f->st[k]->ref > 0) open = 1; if (!open) { file_free(f); return 0; } }
    return (DWORD)s->ref;
}

/* ---- file API ---- */

void STDCALL AVIFileInit(void) {}
void STDCALL AVIFileExit(void) {}

HRESULT STDCALL AVIFileOpenA(AFile **pf, const char *path, UINT mode, const GUID *clsid) {
    AFile *f;
    if (!pf || !path) return AVIERR_BADPARAM;
    *pf = NULL;
    if (mode & 0x1001) return AVIERR_UNSUPPORTED;                               /* OF_WRITE, OF_CREATE */
    f = open_file(path);
    trn("AVIFileOpenA ", path, f ? 1 : 0);
    if (!f) return AVIERR_FILEOPEN;
    *pf = f;
    return AVIERR_OK;
}
HRESULT STDCALL AVIFileOpenW(AFile **pf, const WORD *path, UINT mode, const GUID *clsid) {
    char a[300];
    if (!path || !WideCharToMultiByte(0, 0, path, -1, a, sizeof a, NULL, NULL)) return AVIERR_BADPARAM;
    return AVIFileOpenA(pf, a, mode, clsid);
}
DWORD STDCALL AVIFileAddRef(AFile *f) { return f_addref(f); }
DWORD STDCALL AVIFileRelease(AFile *f) { return f_release(f); }

static void file_info(AFile *f, DWORD *o) {
    int i;
    DWORD w = 0, h = 0, scale = 1, rate = 1, len = 0;
    for (i = 0; i < f->nst; i++) if (f->st[i]->fccType == fccVIDS) {
        BYTE *sh = f->st[i]->strh;
        w = le32(f->st[i]->fmt + 4); h = le32(f->st[i]->fmt + 8);
        scale = le32(sh + 20); rate = le32(sh + 24); len = le32(sh + 32);
        break;
    }
    o[0] = f->avih[1]; o[1] = 0x10 | 0x20; o[2] = 0x01 | 0x02; o[3] = (DWORD)f->nst; o[4] = f->avih[7];
    o[5] = w; o[6] = h; o[7] = scale; o[8] = rate; o[9] = len; o[10] = 0;
}
HRESULT STDCALL AVIFileInfoA(AFile *f, void *info, LONG size) {
    DWORD o[11]; BYTE *p = info;
    if (!f || !info || size < 108) return AVIERR_BADPARAM;
    memset(p, 0, 108);
    file_info(f, o);
    memcpy(p, o, 44);
    memcpy(p + 44, "AVI", 4);
    return AVIERR_OK;
}
HRESULT STDCALL AVIFileInfoW(AFile *f, void *info, LONG size) {
    DWORD o[11]; BYTE *p = info;
    if (!f || !info || size < 172) return AVIERR_BADPARAM;
    memset(p, 0, 172);
    file_info(f, o);
    memcpy(p, o, 44);
    p[44] = 'A'; p[46] = 'V'; p[48] = 'I';
    return AVIERR_OK;
}
HRESULT STDCALL AVIFileGetStream(AFile *f, AStream **ps, DWORD type, LONG n) {
    int i;
    if (!f || !ps) return AVIERR_BADPARAM;
    *ps = NULL;
    for (i = 0; i < f->nst; i++) {
        if (type == 0 || f->st[i]->fccType == type) {
            if (n-- == 0) { *ps = f->st[i]; s_addref(f->st[i]); return AVIERR_OK; }
        }
    }
    return AVIERR_NODATA;
}

/* ---- stream API ---- */

DWORD STDCALL AVIStreamAddRef(AStream *s) { return s_addref(s); }
DWORD STDCALL AVIStreamRelease(AStream *s) { return s_release(s); }

static DWORD scale_of(AStream *s) { DWORD v = le32(s->strh + 20); return v ? v : 1; }
static DWORD rate_of(AStream *s) { DWORD v = le32(s->strh + 24); return v ? v : 1; }
static DWORD length_of(AStream *s) { DWORD v = le32(s->strh + 32); return s->nck && (!v || v > s->nck) && s->fccType == fccVIDS ? s->nck : v; }
static DWORD ssize_of(AStream *s) { return le32(s->strh + 44); }

static void stream_info(AStream *s, DWORD *o) {                  /* the common part of AVISTREAMINFO up to szName */
    BYTE *sh = s->strh;
    DWORD len = length_of(s);
    memset(o, 0, 76);
    o[0] = s->fccType; o[1] = le32(sh + 4); o[2] = le32(sh + 8); o[3] = 0x1;        /* dwCaps: AVIFILECAPS_CANREAD */
    o[4] = (DWORD)le16(sh + 12) | (DWORD)le16(sh + 14) << 16;
    o[5] = scale_of(s); o[6] = rate_of(s); o[7] = le32(sh + 28); o[8] = len; o[9] = le32(sh + 16);
    o[10] = le32(sh + 36); o[11] = le32(sh + 40); o[12] = ssize_of(s);
    o[13] = le16(sh + 48); o[14] = le16(sh + 50); o[15] = le16(sh + 52); o[16] = le16(sh + 54);
    if (s->fccType == fccVIDS && o[15] == 0 && o[16] == 0) { o[15] = le32(s->fmt + 4); o[16] = le32(s->fmt + 8); }
}
HRESULT STDCALL AVIStreamInfoA(AStream *s, void *info, LONG size) {
    DWORD o[19];
    if (!s || !info || size < 140) return AVIERR_BADPARAM;
    stream_info(s, o);
    memset(info, 0, 140);
    memcpy(info, o, 76);
    return AVIERR_OK;
}
HRESULT STDCALL AVIStreamInfoW(AStream *s, void *info, LONG size) {
    DWORD o[19];
    if (!s || !info || size < 204) return AVIERR_BADPARAM;
    stream_info(s, o);
    memset(info, 0, 204);
    memcpy(info, o, 76);
    return AVIERR_OK;
}
HRESULT STDCALL AVIStreamReadFormat(AStream *s, LONG pos, void *fmt, LONG *pcb) {
    if (!s || !pcb) return AVIERR_BADPARAM;
    if (!fmt) { *pcb = (LONG)s->fmtsize; return AVIERR_OK; }
    if ((DWORD)*pcb < s->fmtsize) { memcpy(fmt, s->fmt, (DWORD)*pcb); *pcb = (LONG)s->fmtsize; return AVIERR_BUFFERTOOSMALL; }
    memcpy(fmt, s->fmt, s->fmtsize);
    *pcb = (LONG)s->fmtsize;
    return AVIERR_OK;
}
LONG STDCALL AVIStreamStart(AStream *s) { return s ? (LONG)le32(s->strh + 28) : -1; }
LONG STDCALL AVIStreamLength(AStream *s) { return s ? (LONG)length_of(s) : -1; }
LONG STDCALL AVIStreamSampleToTime(AStream *s, LONG sample) {
    if (!s) return -1;
    return (LONG)((double)sample * 1000.0 * (double)scale_of(s) / (double)rate_of(s) + 0.5);
}
LONG STDCALL AVIStreamTimeToSample(AStream *s, LONG time) {
    if (!s) return -1;
    return (LONG)((double)time * (double)rate_of(s) / (1000.0 * (double)scale_of(s)));
}
LONG STDCALL AVIStreamFindSample(AStream *s, LONG pos, LONG flags) {
    LONG n = (LONG)length_of(s);
    if (!s) return -1;
    if (flags & 0x10000) {                                       /* FIND_FORMAT */
        return pos == 0 ? 0 : -1;
    }
    if (flags & 0x10) {                                          /* FIND_KEY */
        LONG i = pos;
        if (s->fccType != fccVIDS) return pos;
        if (flags & 0x20000) {                                   /* FIND_NEXT */
            for (; i < n && i < (LONG)s->nck; i++) if (s->ck[i].flags & AVIIF_KEYFRAME) return i;
            return -1;
        }
        for (; i >= 0; i--) if (i < (LONG)s->nck && (s->ck[i].flags & AVIIF_KEYFRAME)) return i;
        return -1;
    }
    if (flags & 0x20000) return pos < n ? pos : -1;
    return pos >= 0 && pos < n ? pos : -1;
}

/* raw samples: a video frame is one chunk; audio is counted in samples of nBlockAlign bytes (dwSampleSize) */
HRESULT STDCALL AVIStreamRead(AStream *s, LONG start, LONG samples, void *buf, LONG cb, LONG *pbytes, LONG *psamples) {
    if (!s) return AVIERR_BADPARAM;
    if (pbytes) *pbytes = 0;
    if (psamples) *psamples = 0;
    if (start < 0) return AVIERR_BADPARAM;
    if (ssize_of(s) == 0) {                                      /* one chunk per sample: video */
        Chunk *c;
        if ((DWORD)start >= s->nck) return AVIERR_NODATA;
        c = &s->ck[start];
        if (!buf) { if (pbytes) *pbytes = (LONG)c->size; if (psamples) *psamples = 1; return AVIERR_OK; }
        if ((DWORD)cb < c->size) { if (pbytes) *pbytes = (LONG)c->size; return AVIERR_BUFFERTOOSMALL; }
        if (!rd(s->file->h, c->off, buf, c->size)) return AVIERR_FILEREAD;
        if (pbytes) *pbytes = (LONG)c->size;
        if (psamples) *psamples = 1;
        return AVIERR_OK;
    } else {                                                     /* byte stream cut in chunks: audio */
        DWORD bs = ssize_of(s), want, done = 0, base = 0, i, from;
        DWORD total = 0;
        for (i = 0; i < s->nck; i++) total += s->ck[i].size;
        if ((DWORD)start * bs >= total) return AVIERR_NODATA;
        if (samples < 0 || (DWORD)samples * bs > total - (DWORD)start * bs) samples = (LONG)((total - (DWORD)start * bs) / bs);
        want = (DWORD)samples * bs;
        if (!buf) { if (pbytes) *pbytes = (LONG)want; if (psamples) *psamples = samples; return AVIERR_OK; }
        if (want > (DWORD)cb) { want = (DWORD)cb / bs * bs; }
        from = (DWORD)start * bs;
        for (i = 0; i < s->nck && done < want; i++) {
            DWORD end = base + s->ck[i].size;
            if (end > from) {
                DWORD skip = from > base ? from - base : 0, take = s->ck[i].size - skip;
                if (take > want - done) take = want - done;
                if (!rd(s->file->h, s->ck[i].off + skip, (BYTE *)buf + done, take)) return AVIERR_FILEREAD;
                done += take; from += take;
            }
            base = end;
        }
        if (pbytes) *pbytes = (LONG)done;
        if (psamples) *psamples = (LONG)(done / bs);
        return AVIERR_OK;
    }
}

/* ---- frames ---- */

static int dib_bytes(int w, int h, int bpp) { return ((w * bpp + 31) / 32) * 4 * h; }

static DWORD STDCALL g_addref(void *i) { return (DWORD)++((GetFrame *)i)->ref; }
static void g_free(GetFrame *g);
static DWORD STDCALL g_release(void *i) { GetFrame *g = i; DWORD r = (DWORD)--g->ref; if (!r) g_free(g); return r; }

static BYTE *read_chunk(GetFrame *g, DWORD n, DWORD *size) {
    Chunk *c = &g->s->ck[n];
    if (c->size > g->rawcap) { hfree(g->raw); g->raw = halloc(c->size + 16); g->rawcap = g->raw ? c->size + 16 : 0; }
    if (!g->raw || !rd(g->s->file->h, c->off, g->raw, c->size)) return NULL;
    *size = c->size;
    return g->raw;
}

static void *STDCALL g_getframe(void *i, LONG pos) {
    GetFrame *g = i;
    trn("GetFrame ", NULL, pos);
    AStream *s = g->s;
    BYTE *bi = s->fmt;
    int w = (int)le32(bi + 4), h = (int)le32(bi + 8), bits = le16(bi + 14);
    DWORD comp = le32(bi + 16), n, size;
    if (h < 0) h = -h;
    if (pos < 0) pos = 0;
    n = (DWORD)pos;
    if (s->nck == 0) return NULL;
    if (n >= s->nck) n = s->nck - 1;
    if (comp == 0 || comp == 3) {                                /* BI_RGB (BI_BITFIELDS): the chunk is the picture */
        DWORD hdr = le32(bi), pal = 0, need, pix;
        BYTE *d;
        if (hdr > s->fmtsize) hdr = s->fmtsize;
        pal = s->fmtsize > hdr ? s->fmtsize - hdr : 0;
        d = read_chunk(g, n, &size);
        if (!d) return NULL;
        pix = dib_bytes(w, h, bits);
        need = hdr + pal + pix;
        if (need > g->bufsize) { hfree(g->buf); g->buf = halloc(need); g->bufsize = g->buf ? need : 0; }
        if (!g->buf) return NULL;
        memcpy(g->buf, bi, hdr + pal);
        memset(g->buf + hdr + pal, 0, pix);
        memcpy(g->buf + hdr + pal, d, size < pix ? size : pix);
        return g->buf;
    }
    if (g->host) {
        const BYTE *src; int stride, ob = g->bpp, x, y, row;
        DWORD need, rq[5], idx = g->cum[n];
        BYTE *out;
        idx = idx ? idx - 1 : 0;
        rq[0] = 4; rq[1] = g->host; rq[2] = idx; rq[3] = (DWORD)g->hbuf; rq[4] = (DWORD)w * h * 3;
        if (!vc(rq, 5)) return NULL;
        src = g->hbuf; stride = w * 3;
        row = ((w * ob + 31) / 32) * 4;
        need = 40 + (DWORD)row * h;
        if (need > g->bufsize) { hfree(g->buf); g->buf = halloc(need); g->bufsize = g->buf ? need : 0; }
        if (!g->buf) return NULL;
        memset(g->buf, 0, 40);
        out = g->buf;
        *(DWORD *)out = 40; *(LONG *)(out + 4) = w; *(LONG *)(out + 8) = h; *(WORD *)(out + 12) = 1; *(WORD *)(out + 14) = (WORD)ob;
        *(DWORD *)(out + 20) = (DWORD)row * h;
        for (y = 0; y < h; y++) {
            const BYTE *sp = src + (long)y * stride;
            BYTE *dp = out + 40 + (long)(h - 1 - y) * row;
            if (ob == 24) memcpy(dp, sp, (DWORD)w * 3);
            else if (ob == 32) for (x = 0; x < w; x++) { dp[x * 4] = sp[x * 3]; dp[x * 4 + 1] = sp[x * 3 + 1]; dp[x * 4 + 2] = sp[x * 3 + 2]; dp[x * 4 + 3] = 0; }
            else for (x = 0; x < w; x++) *(WORD *)(dp + x * 2) = (WORD)((sp[x * 3 + 2] >> 3) << 10 | (sp[x * 3 + 1] >> 3) << 5 | (sp[x * 3] >> 3));
        }
        return g->buf;
    }
    if (comp == FCC('c', 'v', 'i', 'd') || comp == FCC('C', 'V', 'I', 'D')) {
        long from, k;
        const BYTE *src; int stride, x, y, ob = g->bpp, row;
        DWORD need;
        BYTE *out;
        if (!g->cv) { g->cv = cvid_open(w, h); g->cur = -1; if (!g->cv) return NULL; }
        if ((long)n != g->cur) {
            from = g->cur + 1;
            if ((long)n < g->cur || g->cur < 0) from = 0;
            /* the last key frame in (cur, n] restarts the decoding */
            for (k = (long)n; k >= from; k--) if (s->ck[k].flags & AVIIF_KEYFRAME) { from = k; break; }
            if (from > 0 && !(s->ck[from].flags & AVIIF_KEYFRAME) && (long)n < g->cur) from = 0;
            for (k = from; k <= (long)n; k++) {
                BYTE *d = read_chunk(g, (DWORD)k, &size);
                int st;
                if (!d) return NULL;
                if (size) cvid_decode(g->cv, d, size, &st);
            }
            g->cur = (long)n;
        }
        src = cvid_picture(g->cv, &stride);
        if (!src) return NULL;
        row = ((w * ob + 31) / 32) * 4;
        need = 40 + (DWORD)row * h;
        if (need > g->bufsize) { hfree(g->buf); g->buf = halloc(need); g->bufsize = g->buf ? need : 0; }
        if (!g->buf) return NULL;
        memset(g->buf, 0, 40);
        out = g->buf;
        *(DWORD *)out = 40; *(LONG *)(out + 4) = w; *(LONG *)(out + 8) = h; *(WORD *)(out + 12) = 1; *(WORD *)(out + 14) = (WORD)ob;
        *(DWORD *)(out + 20) = (DWORD)row * h;
        for (y = 0; y < h; y++) {
            const BYTE *sp = src + (long)y * stride;
            BYTE *dp = out + 40 + (long)(h - 1 - y) * row;
            if (ob == 24) memcpy(dp, sp, (DWORD)w * 3);
            else if (ob == 32) for (x = 0; x < w; x++) { dp[x * 4] = sp[x * 3]; dp[x * 4 + 1] = sp[x * 3 + 1]; dp[x * 4 + 2] = sp[x * 3 + 2]; dp[x * 4 + 3] = 0; }
            else for (x = 0; x < w; x++) *(WORD *)(dp + x * 2) = (WORD)((sp[x * 3 + 2] >> 3) << 10 | (sp[x * 3 + 1] >> 3) << 5 | (sp[x * 3] >> 3));
        }
        return g->buf;
    }
    return NULL;
}
static HRESULT STDCALL g_begin(void *i, LONG a, LONG b, LONG c) { return AVIERR_OK; }
static HRESULT STDCALL g_end(void *i) { return AVIERR_OK; }
static HRESULT STDCALL g_setformat(void *i, void *bi, void *bits, int x, int y, int dx, int dy) { return AVIERR_OK; }
static HRESULT STDCALL g_qi(void *i, const GUID *iid, void **out) { if (out) *out = NULL; return E_NOINTERFACE; }
static const void *vt_getframe[] = { g_qi, g_addref, g_release, g_getframe, g_begin, g_end, g_setformat };

static void g_free(GetFrame *g) {
    cvid_close(g->cv);
    if (g->host) { DWORD rq[2]; rq[0] = 5; rq[1] = g->host; vc(rq, 2); }
    hfree(g->buf); hfree(g->raw); hfree(g->cum); hfree(g->hbuf);
    s_release(g->s);
    hfree(g);
}

/* the host decodes any other codec: it gets the whole file, then gives the pictures one by one */
static int host_open(GetFrame *g) {
    AStream *s = g->s;
    DWORD rq[4], i, pos = 0, size = s->file->size, w = le32(s->fmt + 4), h = le32(s->fmt + 8), n = 0;
    BYTE *blk;
    if ((int)h < 0) h = (DWORD)-(int)h;
    rq[0] = 1; rq[1] = w; rq[2] = h;
    g->host = vc(rq, 3);
    if (!g->host) return 0;
    blk = halloc(1 << 20);
    g->cum = halloc((s->nck + 1) * sizeof(DWORD));
    g->hbuf = halloc(w * h * 3);
    if (!blk || !g->cum || !g->hbuf) goto fail;
    while (pos < size) {
        DWORD n1 = size - pos > (1 << 20) ? (1 << 20) : size - pos;
        if (!rd(s->file->h, pos, blk, n1)) goto fail;
        rq[0] = 2; rq[1] = g->host; rq[2] = (DWORD)blk; rq[3] = n1;
        if (!vc(rq, 4)) goto fail;
        pos += n1;
    }
    rq[0] = 3; rq[1] = g->host;
    if (!vc(rq, 2)) goto fail;
    for (i = 0; i < s->nck; i++) { if (s->ck[i].size) n++; g->cum[i] = n; }
    hfree(blk);
    return 1;
fail:
    hfree(blk);
    rq[0] = 5; rq[1] = g->host; vc(rq, 2);
    g->host = 0;
    return 0;
}

void *STDCALL AVIStreamGetFrameOpen(AStream *s, const BYTE *wanted) {
    GetFrame *g;
    DWORD comp;
    int bits, local;
    if (!s || s->fccType != fccVIDS || !s->fmt || s->fmtsize < 40) return NULL;
    comp = le32(s->fmt + 16);
    bits = le16(s->fmt + 14);
    trn("GetFrameOpen comp ", NULL, (LONG)comp);
    local = comp == 0 || comp == 3 || ((comp == FCC('c', 'v', 'i', 'd') || comp == FCC('C', 'V', 'I', 'D')) && bits != 8);
    if (!local && !s->nck) return NULL;
    g = halloc(sizeof(GetFrame));
    if (!g) return NULL;
    g->vt = vt_getframe; g->ref = 1; g->s = s; g->cur = -1; g->bpp = 24;
    if (!local && !host_open(g)) { hfree(g); return NULL; }
    if (wanted && (DWORD)(unsigned long)wanted > 1) {
        int wb = le16(wanted + 14);
        if (wb == 16 || wb == 32) g->bpp = wb;
    }
    s_addref(s);
    return g;
}
void *STDCALL AVIStreamGetFrame(GetFrame *g, LONG pos) { return g ? g_getframe(g, pos) : NULL; }
HRESULT STDCALL AVIStreamGetFrameClose(GetFrame *g) { if (g) g_release(g); return AVIERR_OK; }

HRESULT STDCALL AVIStreamOpenFromFileA(AStream **ps, const char *path, DWORD type, LONG n, UINT mode, const GUID *clsid) {
    AFile *f = NULL;
    HRESULT hr = AVIFileOpenA(&f, path, mode, clsid);
    if (hr) return hr;
    hr = AVIFileGetStream(f, ps, type, n);
    AVIFileRelease(f);
    return hr;
}
HRESULT STDCALL AVIStreamOpenFromFileW(AStream **ps, const WORD *path, DWORD type, LONG n, UINT mode, const GUID *clsid) {
    char a[300];
    if (!path || !WideCharToMultiByte(0, 0, path, -1, a, sizeof a, NULL, NULL)) return AVIERR_BADPARAM;
    return AVIStreamOpenFromFileA(ps, a, type, n, mode, clsid);
}

/* the interface tables of IAVIFile and IAVIStream: the API functions take the object first, as the methods do */
static HRESULT STDCALL v_notimpl(void *i) { return E_NOTIMPL; }
static const void *vt_stream[] = {
    no_qi, s_addref, s_release, v_notimpl /*Create*/, AVIStreamInfoW, AVIStreamFindSample, AVIStreamReadFormat, v_notimpl /*SetFormat*/,
    AVIStreamRead, v_notimpl /*Write*/, v_notimpl /*Delete*/, v_notimpl /*ReadData*/, v_notimpl /*WriteData*/, v_notimpl /*SetInfo*/,
};
static const void *vt_file[] = {
    no_qi, f_addref, f_release, AVIFileInfoW, AVIFileGetStream, v_notimpl /*CreateStream*/, v_notimpl, v_notimpl, v_notimpl, v_notimpl,
};

BOOL STDCALL DllMain(void *h, DWORD reason, void *r) { return 1; }
