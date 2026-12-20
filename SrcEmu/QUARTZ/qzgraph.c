/* QUARTZ.DLL of HX's fork: a DirectShow filter graph that plays what demos play with it, one music file through
   IGraphBuilder::RenderFile + IMediaControl::Run + IMediaEvent::WaitForCompletion. MP3 (minimp3, public domain) and
   16-bit PCM WAV are decoded in the program's process and played with waveOut. CoCreateInstance of OLE32 loads this DLL for
   CLSID_FilterGraph when the registry has no server for it. Freestanding C, built by build-linux/build-quartz.sh. */
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef int BOOL;
typedef long long LONGLONG;
typedef long HRESULT;
typedef unsigned long ULONG;
typedef void *HANDLE;
typedef unsigned int UINT;
typedef unsigned int size_t_;
#define STDCALL __stdcall
#define NULL ((void *)0)

typedef struct { DWORD d1; WORD d2, d3; BYTE d4[8]; } GUID;

#define S_OK 0
#define S_FALSE 1
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_POINTER ((HRESULT)0x80004003L)
#define E_ABORT ((HRESULT)0x80004004L)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define CLASS_E_NOAGGREGATION ((HRESULT)0x80040110L)
#define CLASS_E_CLASSNOTAVAILABLE ((HRESULT)0x80040111L)
#define VFW_E_CANNOT_RENDER ((HRESULT)0x80040217L)
#define VFW_E_NOT_FOUND ((HRESULT)0x80040216L)
#define VFW_S_STATE_INTERMEDIATE ((HRESULT)0x00040237L)
#define EC_COMPLETE 1

__declspec(dllimport) void *STDCALL GetProcessHeap(void);
__declspec(dllimport) void *STDCALL HeapAlloc(void *, DWORD, DWORD);
__declspec(dllimport) void *STDCALL HeapReAlloc(void *, DWORD, void *, DWORD);
__declspec(dllimport) BOOL STDCALL HeapFree(void *, DWORD, void *);
__declspec(dllimport) HANDLE STDCALL CreateFileA(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
__declspec(dllimport) BOOL STDCALL ReadFile(HANDLE, void *, DWORD, DWORD *, void *);
__declspec(dllimport) DWORD STDCALL GetFileSize(HANDLE, DWORD *);
__declspec(dllimport) BOOL STDCALL CloseHandle(HANDLE);
__declspec(dllimport) HANDLE STDCALL CreateThread(void *, DWORD, DWORD (STDCALL *)(void *), void *, DWORD, DWORD *);
__declspec(dllimport) HANDLE STDCALL CreateEventA(void *, BOOL, BOOL, const char *);
__declspec(dllimport) BOOL STDCALL SetEvent(HANDLE);
__declspec(dllimport) BOOL STDCALL ResetEvent(HANDLE);
__declspec(dllimport) DWORD STDCALL WaitForSingleObject(HANDLE, DWORD);
__declspec(dllimport) void STDCALL Sleep(DWORD);
__declspec(dllimport) DWORD STDCALL GetTickCount(void);
__declspec(dllimport) int STDCALL WideCharToMultiByte(UINT, DWORD, const WORD *, int, char *, int, const char *, BOOL *);

typedef struct { WORD wFormatTag, nChannels; DWORD nSamplesPerSec, nAvgBytesPerSec; WORD nBlockAlign, wBitsPerSample, cbSize; } WAVEFORMATEX;
typedef struct wavehdr { char *lpData; DWORD dwBufferLength, dwBytesRecorded, dwUser, dwFlags, dwLoops; struct wavehdr *lpNext; DWORD reserved; } WAVEHDR;
__declspec(dllimport) UINT STDCALL waveOutOpen(HANDLE *, UINT, const WAVEFORMATEX *, DWORD, DWORD, DWORD);
__declspec(dllimport) UINT STDCALL waveOutClose(HANDLE);
__declspec(dllimport) UINT STDCALL waveOutPrepareHeader(HANDLE, WAVEHDR *, UINT);
__declspec(dllimport) UINT STDCALL waveOutUnprepareHeader(HANDLE, WAVEHDR *, UINT);
__declspec(dllimport) UINT STDCALL waveOutWrite(HANDLE, WAVEHDR *, UINT);
__declspec(dllimport) UINT STDCALL waveOutReset(HANDLE);
__declspec(dllimport) UINT STDCALL waveOutPause(HANDLE);
__declspec(dllimport) UINT STDCALL waveOutRestart(HANDLE);
#define WHDR_DONE 1
#define WAVE_MAPPER ((UINT)-1)

void *memcpy(void *d, const void *s, unsigned n) { BYTE *a = d; const BYTE *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, unsigned n) {
    BYTE *a = d; const BYTE *b = s;
    if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
void *memset(void *d, int c, unsigned n) { BYTE *a = d; while (n--) *a++ = (BYTE)c; return d; }
int memcmp(const void *x, const void *y, unsigned n) {
    const BYTE *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a - *b;
    return 0;
}
int _fltused = 1;

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#include "minimp3.h"

/* ---- the graph ---- */

#define NBUF 4
#define BUFSAMPLES 4096                      /* sample frames per buffer */
enum { IF_BUILDER, IF_CONTROL, IF_EVENT, IF_POSITION, IF_SEEKING, IF_AUDIO, IF_COUNT };
typedef struct G G;
typedef struct { const void *vt; int k; } Iface;

struct G {
    Iface ifs[IF_COUNT];
    LONG ref;
    /* media */
    BYTE *data; DWORD size, start;           /* file, offset of the audio */
    int kind;                                /* 0 none, 1 mp3, 2 wav */
    int rate, ch;
    LONGLONG total;                          /* sample frames */
    DWORD wavpos, wavend;
    /* playback */
    mp3dec_t dec; DWORD pos;                 /* decoder, offset of the next frame */
    int state;                               /* 0 stopped, 1 paused, 2 running */
    volatile int quit, complete, eof, thread_on;
    HANDLE hthread, hevent, hwo;
    WAVEHDR hdr[NBUF]; short *buf[NBUF]; int queued[NBUF];
    LONGLONG played, base;                   /* sample frames played since base, base offset */
    LONGLONG nextbase;
    int volume;                              /* 1/100 dB, 0 .. -10000 */
    int event_pending, event_taken;
    short pcm[MINIMP3_MAX_SAMPLES_PER_FRAME];
};

static const GUID IID_IUnknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
#define MK(a) {a, 0x0AD4, 0x11CE, {0xB0, 0x3A, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70}}
static const GUID IID_IGraphBuilder = MK(0x56A868A9), IID_IFilterGraph = MK(0x56A8689F), IID_IMediaControl = MK(0x56A868B1),
    IID_IMediaEvent = MK(0x56A868B6), IID_IMediaEventEx = MK(0x56A868C0), IID_IMediaPosition = MK(0x56A868B2),
    IID_IBasicAudio = MK(0x56A868B3);
static const GUID IID_IMediaSeeking = {0x36B73880, 0xC2C8, 0x11CF, {0x8B, 0x46, 0x00, 0x80, 0x5F, 0x6C, 0xEF, 0x60}};
static const GUID CLSID_FilterGraph = {0xE436EBB3, 0x524F, 0x11CE, {0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70}};
static const GUID CLSID_FilterGraphNoThread = {0xE436EBB8, 0x524F, 0x11CE, {0x9F, 0x53, 0x00, 0x20, 0xAF, 0x0B, 0xA7, 0x70}};
static const GUID IID_IClassFactory = {1, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID TIME_FORMAT_MEDIA_TIME = {0x7B785974, 0x8C82, 0x11CF, {0xBC, 0x0C, 0x00, 0xAA, 0x00, 0xAC, 0x74, 0xF6}};

static int geq(const GUID *a, const GUID *b) { return memcmp(a, b, sizeof(GUID)) == 0; }
static G *self(void *i) { Iface *f = i; return (G *)((char *)f - f->k * sizeof(Iface)); }
static void *halloc(DWORD n) { return HeapAlloc(GetProcessHeap(), 8, n ? n : 1); }
static void hfree(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

/* volume: 1/100 dB to a 16.16 factor (6 dB steps by shifting, the rest interpolated) */
static int vol_factor(int v) {
    int q, r, m;
    if (v >= 0) return 65536;
    if (v <= -10000) return 0;
    q = (-v) / 602; r = (-v) % 602;
    m = 65536 >> q;
    return m - (int)(((long long)(m >> 1) * r) / 602);
}

/* ---- decoding ---- */

static DWORD id3_skip(const BYTE *d, DWORD n) {
    if (n >= 10 && d[0] == 'I' && d[1] == 'D' && d[2] == '3')
        return 10 + (((DWORD)d[6] & 0x7F) << 21 | ((DWORD)d[7] & 0x7F) << 14 | ((DWORD)d[8] & 0x7F) << 7 | ((DWORD)d[9] & 0x7F));
    return 0;
}

static DWORD le32(const BYTE *p) { return p[0] | p[1] << 8 | p[2] << 16 | (DWORD)p[3] << 24; }

static int open_media(G *g, const char *path) {
    HANDLE f = CreateFileA(path, 0x80000000, 1, NULL, 3, 0, NULL);
    DWORD n, got = 0, off;
    mp3dec_frame_info_t info;
    if (f == (HANDLE)-1) return 0;
    n = GetFileSize(f, NULL);
    g->data = halloc(n + 16);
    if (!g->data || !ReadFile(f, g->data, n, &got, NULL) || got != n) { CloseHandle(f); return 0; }
    CloseHandle(f);
    g->size = n;
    if (n > 44 && memcmp(g->data, "RIFF", 4) == 0 && memcmp(g->data + 8, "WAVE", 4) == 0) {
        DWORD p = 12;
        while (p + 8 <= n) {
            DWORD len = le32(g->data + p + 4);
            if (memcmp(g->data + p, "fmt ", 4) == 0 && len >= 16) {
                if ((g->data[p + 8] | g->data[p + 9] << 8) != 1 || (g->data[p + 22] | g->data[p + 23] << 8) != 16) return 0;
                g->ch = g->data[p + 10]; g->rate = (int)le32(g->data + p + 12);
            } else if (memcmp(g->data + p, "data", 4) == 0) {
                g->wavpos = g->start = p + 8; g->wavend = p + 8 + len > n ? n : p + 8 + len;
                g->total = (g->wavend - g->wavpos) / (g->ch * 2);
                g->kind = 2;
                return g->ch > 0 && g->ch <= 2 && g->rate > 0;
            }
            p += 8 + len + (len & 1);
        }
        return 0;
    }
    off = id3_skip(g->data, n);
    g->start = off;
    mp3dec_init(&g->dec);
    /* length: walk the frames without decoding them */
    {
        DWORD p = off; LONGLONG samples = 0;
        while (p < n) {
            int s = mp3dec_decode_frame(&g->dec, g->data + p, (int)(n - p), NULL, &info);
            if (info.frame_bytes <= 0) break;
            if (s) { samples += s; if (!g->rate) { g->rate = info.hz; g->ch = info.channels; } }
            p += (DWORD)info.frame_bytes;
        }
        g->total = samples;
        if (!samples) return 0;
        g->kind = 1;
    }
    return 1;
}

/* the next frame of sample frames into out (up to max), returns the number of sample frames (0 at the end) */
static int decode_some(G *g, short *out, int max) {
    int done = 0;
    if (g->kind == 2) {
        DWORD avail = (g->wavend - g->wavpos) / (g->ch * 2);
        int n = max < (int)avail ? max : (int)avail;
        memcpy(out, g->data + g->wavpos, (DWORD)n * g->ch * 2);
        g->wavpos += (DWORD)n * g->ch * 2;
        return n;
    }
    while (done + 1152 <= max && g->pos < g->size) {
        mp3dec_frame_info_t info;
        int s = mp3dec_decode_frame(&g->dec, g->data + g->pos, (int)(g->size - g->pos), g->pcm, &info);
        if (info.frame_bytes <= 0) { g->pos = g->size; break; }
        g->pos += (DWORD)info.frame_bytes;
        if (s) {
            int i, c = info.channels;
            if (c == g->ch) { for (i = 0; i < s * c; i++) out[done * g->ch + i] = g->pcm[i]; }
            else for (i = 0; i < s; i++) { out[(done + i) * g->ch] = g->pcm[i * c]; if (g->ch == 2) out[(done + i) * 2 + 1] = g->pcm[i * c]; }
            done += s;
        }
    }
    return done;
}

static void seek_to(G *g, LONGLONG frames) {
    if (frames < 0) frames = 0;
    if (frames > g->total) frames = g->total;
    if (g->kind == 2) { g->wavpos = g->start + (DWORD)frames * g->ch * 2; }
    else {
        LONGLONG s = 0; DWORD p = g->start;
        mp3dec_init(&g->dec);
        while (p < g->size && s < frames) {
            mp3dec_frame_info_t info;
            int n = mp3dec_decode_frame(&g->dec, g->data + p, (int)(g->size - p), NULL, &info);
            if (info.frame_bytes <= 0) break;
            s += n; p += (DWORD)info.frame_bytes;
        }
        g->pos = p;
        frames = s;
    }
    g->base = frames; g->played = 0; g->eof = 0; g->complete = 0;
}

/* ---- playback thread ---- */

static void scale(G *g, short *p, int n) {
    int f = vol_factor(g->volume), i;
    if (f == 65536) return;
    for (i = 0; i < n; i++) p[i] = (short)(((int)p[i] * (long long)f) >> 16);
}

static DWORD STDCALL player(void *arg) {
    G *g = arg;
    int i;
    while (!g->quit) {
        int busy = 0;
        if (g->state == 2) {
            for (i = 0; i < NBUF; i++) {
                if (g->queued[i] && (g->hdr[i].dwFlags & WHDR_DONE)) { g->queued[i] = 0; g->played += g->hdr[i].dwBytesRecorded / (g->ch * 2); }
                if (!g->queued[i] && !g->eof) {
                    int n = decode_some(g, g->buf[i], BUFSAMPLES);
                    if (n <= 0) { g->eof = 1; continue; }
                    scale(g, g->buf[i], n * g->ch);
                    g->hdr[i].dwBufferLength = (DWORD)n * g->ch * 2;
                    g->hdr[i].dwBytesRecorded = g->hdr[i].dwBufferLength;
                    g->hdr[i].dwFlags &= ~WHDR_DONE;
                    g->queued[i] = 1;
                    waveOutWrite(g->hwo, &g->hdr[i], sizeof(WAVEHDR));
                }
                if (g->queued[i]) busy = 1;
            }
            if (g->eof && !busy && !g->complete) { g->complete = 1; g->event_pending = 1; SetEvent(g->hevent); }
        }
        Sleep(10);
    }
    g->thread_on = 0;
    return 0;
}

static int wave_open(G *g) {
    WAVEFORMATEX wf; int i;
    if (g->hwo) return 1;
    wf.wFormatTag = 1; wf.nChannels = (WORD)g->ch; wf.nSamplesPerSec = (DWORD)g->rate; wf.wBitsPerSample = 16;
    wf.nBlockAlign = (WORD)(g->ch * 2); wf.nAvgBytesPerSec = wf.nSamplesPerSec * wf.nBlockAlign; wf.cbSize = 0;
    if (waveOutOpen(&g->hwo, WAVE_MAPPER, &wf, 0, 0, 0)) { g->hwo = NULL; return 0; }
    for (i = 0; i < NBUF; i++) {
        if (!g->buf[i]) g->buf[i] = halloc(BUFSAMPLES * 2 * 2);
        memset(&g->hdr[i], 0, sizeof(WAVEHDR));
        g->hdr[i].lpData = (char *)g->buf[i];
        g->hdr[i].dwBufferLength = BUFSAMPLES * g->ch * 2;
        waveOutPrepareHeader(g->hwo, &g->hdr[i], sizeof(WAVEHDR));
        g->hdr[i].dwFlags |= WHDR_DONE;
        g->queued[i] = 0;
    }
    return 1;
}

static void wave_close(G *g) {
    int i;
    if (!g->hwo) return;
    waveOutReset(g->hwo);
    for (i = 0; i < NBUF; i++) { waveOutUnprepareHeader(g->hwo, &g->hdr[i], sizeof(WAVEHDR)); g->queued[i] = 0; }
    waveOutClose(g->hwo);
    g->hwo = NULL;
}

static HRESULT do_run(G *g) {
    if (!g->kind) return S_OK;
    if (g->state == 2) return S_OK;
    if (g->state == 0 && g->complete) seek_to(g, 0);
    if (!wave_open(g)) return E_FAIL;
    if (g->state == 1) waveOutRestart(g->hwo);
    g->state = 2;
    if (!g->thread_on) {
        g->quit = 0; g->thread_on = 1;
        g->hthread = CreateThread(NULL, 0x20000, player, g, 0, NULL);
        if (!g->hthread) { g->thread_on = 0; g->state = 0; return E_FAIL; }
    }
    return S_OK;
}

static void stop_thread(G *g) {
    if (g->thread_on) {
        DWORD t = GetTickCount();
        g->quit = 1;
        while (g->thread_on && GetTickCount() - t < 1000) Sleep(5);
        if (g->hthread) { CloseHandle(g->hthread); g->hthread = NULL; }
        g->thread_on = 0;
    }
}

static HRESULT do_stop(G *g) {
    stop_thread(g);
    wave_close(g);
    if (g->state) { g->base += g->played; g->played = 0; }
    g->state = 0;
    return S_OK;
}

static LONGLONG cur_frames(G *g) {
    int i; LONGLONG p = g->played;
    if (g->state == 2 && g->hwo) {
        /* buffers already played but not yet counted */
        for (i = 0; i < NBUF; i++) if (g->queued[i] && (g->hdr[i].dwFlags & WHDR_DONE)) p += g->hdr[i].dwBytesRecorded / (g->ch * 2);
    }
    p += g->base;
    return p > g->total ? g->total : p;
}

/* ---- IUnknown, shared ---- */

static HRESULT STDCALL qi(void *i, const GUID *iid, void **out) {
    G *g = self(i); int k = -1;
    if (!out) return E_POINTER;
    if (geq(iid, &IID_IUnknown) || geq(iid, &IID_IGraphBuilder) || geq(iid, &IID_IFilterGraph)) k = IF_BUILDER;
    else if (geq(iid, &IID_IMediaControl)) k = IF_CONTROL;
    else if (geq(iid, &IID_IMediaEvent) || geq(iid, &IID_IMediaEventEx)) k = IF_EVENT;
    else if (geq(iid, &IID_IMediaPosition)) k = IF_POSITION;
    else if (geq(iid, &IID_IMediaSeeking)) k = IF_SEEKING;
    else if (geq(iid, &IID_IBasicAudio)) k = IF_AUDIO;
    if (k < 0) { *out = NULL; return E_NOINTERFACE; }
    g->ref++;
    *out = &g->ifs[k];
    return S_OK;
}
static ULONG STDCALL addref(void *i) { return (ULONG)++self(i)->ref; }
static ULONG STDCALL release(void *i) {
    G *g = self(i); int k;
    if (--g->ref > 0) return (ULONG)g->ref;
    do_stop(g);
    for (k = 0; k < NBUF; k++) hfree(g->buf[k]);
    if (g->hevent) CloseHandle(g->hevent);
    hfree(g->data);
    hfree(g);
    return 0;
}
/* IDispatch of the automation interfaces: no type information */
static HRESULT STDCALL d_count(void *i, UINT *n) { if (n) *n = 0; return S_OK; }
static HRESULT STDCALL d_info(void *i, UINT a, DWORD b, void **c) { return E_NOTIMPL; }
static HRESULT STDCALL d_ids(void *i, const GUID *a, void *b, UINT c, DWORD d, LONG *e) { return E_NOTIMPL; }
static HRESULT STDCALL d_invoke(void *i, LONG a, const GUID *b, DWORD c, WORD d, void *e, void *f, void *h, UINT *j) { return E_NOTIMPL; }

/* ---- IGraphBuilder ---- */

static HRESULT STDCALL b_1(void *i, void *a) { return E_NOTIMPL; }
static HRESULT STDCALL b_2(void *i, void *a, void *b) { return E_NOTIMPL; }
static HRESULT STDCALL b_3(void *i, void *a, void *b, void *c) { return E_NOTIMPL; }
static HRESULT STDCALL b_ok0(void *i) { return S_OK; }
static HRESULT STDCALL b_ok1(void *i, void *a) { return S_OK; }

static HRESULT render(G *g, const WORD *w) {
    char path[300];
    if (!w) return E_POINTER;
    if (!WideCharToMultiByte(0, 0, w, -1, path, sizeof path, NULL, NULL)) return E_FAIL;
    do_stop(g);
    hfree(g->data); g->data = NULL; g->kind = 0; g->rate = g->ch = 0; g->total = 0;
    g->base = g->played = 0; g->complete = g->eof = 0; g->event_pending = 0; ResetEvent(g->hevent);
    if (!open_media(g, path)) { hfree(g->data); g->data = NULL; g->kind = 0; return VFW_E_CANNOT_RENDER; }
    g->pos = g->start;
    mp3dec_init(&g->dec);
    if (g->kind == 2) g->wavpos = g->start;
    return S_OK;
}
static HRESULT STDCALL b_renderfile(void *i, const WORD *file, const WORD *pl) { return render(self(i), file); }
static HRESULT STDCALL b_addsource(void *i, const WORD *file, const WORD *name, void **f) { if (f) *f = NULL; return render(self(i), file); }

static const void *vt_builder[] = {
    qi, addref, release,
    b_2 /*AddFilter*/, b_1 /*RemoveFilter*/, b_1 /*EnumFilters*/, b_2 /*FindFilterByName*/, b_3 /*ConnectDirect*/, b_1 /*Reconnect*/,
    b_1 /*Disconnect*/, b_ok0 /*SetDefaultSyncSource*/, b_2 /*Connect*/, b_1 /*Render*/, b_renderfile, b_addsource,
    b_ok1 /*SetLogFile*/, b_ok0 /*Abort*/, b_ok0 /*ShouldOperationContinue*/,
};

/* ---- IMediaControl ---- */

static HRESULT STDCALL c_run(void *i) { return do_run(self(i)); }
static HRESULT STDCALL c_pause(void *i) {
    G *g = self(i);
    if (g->state == 2) { if (g->hwo) waveOutPause(g->hwo); g->state = 1; }
    return S_OK;
}
static HRESULT STDCALL c_stop(void *i) { return do_stop(self(i)); }
static HRESULT STDCALL c_getstate(void *i, LONG ms, LONG *st) { if (!st) return E_POINTER; *st = self(i)->state; return S_OK; }
static HRESULT STDCALL c_render(void *i, const WORD *bstr) { return render(self(i), bstr); }
static HRESULT STDCALL c_addsource(void *i, const WORD *bstr, void **f) { if (f) *f = NULL; return render(self(i), bstr); }
static HRESULT STDCALL c_coll(void *i, void **p) { if (p) *p = NULL; return E_NOTIMPL; }
static const void *vt_control[] = {
    qi, addref, release, d_count, d_info, d_ids, d_invoke,
    c_run, c_pause, c_stop, c_getstate, c_render, c_addsource, c_coll, c_coll, c_stop /*StopWhenReady*/,
};

/* ---- IMediaEvent(Ex) ---- */

static HRESULT STDCALL e_handle(void *i, HANDLE *h) { if (!h) return E_POINTER; *h = self(i)->hevent; return S_OK; }
static HRESULT take(G *g, LONG *code, LONG *p1, LONG *p2) {
    if (g->event_pending) { g->event_pending = 0; if (code) *code = EC_COMPLETE; if (p1) *p1 = 0; if (p2) *p2 = 0; ResetEvent(g->hevent); return S_OK; }
    return E_ABORT;
}
static HRESULT STDCALL e_getevent(void *i, LONG *code, LONG *p1, LONG *p2, LONG ms) {
    G *g = self(i); DWORD t = GetTickCount();
    for (;;) {
        if (take(g, code, p1, p2) == S_OK) return S_OK;
        if (ms == 0 || (ms > 0 && GetTickCount() - t >= (DWORD)ms)) return E_ABORT;
        Sleep(10);
    }
}
static HRESULT STDCALL e_wait(void *i, LONG ms, LONG *code) {
    G *g = self(i); DWORD t = GetTickCount();
    if (g->state != 2 && !g->complete) { if (code) *code = 0; return E_ABORT; }
    for (;;) {
        if (g->complete) { if (code) *code = EC_COMPLETE; g->event_pending = 0; return S_OK; }
        if (g->state != 2) { if (code) *code = 0; return E_ABORT; }
        if (ms >= 0 && GetTickCount() - t >= (DWORD)ms) { if (code) *code = 0; return (HRESULT)0x80040227L; /* VFW_E_WRONG_STATE? timeout */ }
        Sleep(10);
    }
}
static HRESULT STDCALL e_1(void *i, LONG a) { return S_OK; }
static HRESULT STDCALL e_free(void *i, LONG a, LONG b, LONG c) { return S_OK; }
static HRESULT STDCALL e_notify(void *i, LONG a, LONG b, LONG c) { return S_OK; }
static HRESULT STDCALL e_getflags(void *i, LONG *f) { if (f) *f = 0; return S_OK; }
static const void *vt_event[] = {
    qi, addref, release, d_count, d_info, d_ids, d_invoke,
    e_handle, e_getevent, e_wait, e_1, e_1, e_free, e_notify, e_1, e_getflags,
};

/* ---- IMediaPosition (REFTIME = double, in seconds; passed by value as two dwords) ---- */

static double secs(G *g, LONGLONG f) { return g->rate ? (double)f / (double)g->rate : 0.0; }
static HRESULT STDCALL p_duration(void *i, double *d) { G *g = self(i); if (!d) return E_POINTER; *d = secs(g, g->total); return S_OK; }
static HRESULT STDCALL p_put_cur(void *i, double t) {
    G *g = self(i); int was = g->state;
    if (!g->kind) return E_FAIL;
    if (was == 2) { stop_thread(g); wave_close(g); g->state = 0; }
    seek_to(g, (LONGLONG)(t * g->rate));
    if (was == 2) do_run(g);
    return S_OK;
}
static HRESULT STDCALL p_get_cur(void *i, double *d) { G *g = self(i); if (!d) return E_POINTER; *d = secs(g, cur_frames(g)); return S_OK; }
static HRESULT STDCALL p_get_stop(void *i, double *d) { return p_duration(i, d); }
static HRESULT STDCALL p_put_dbl(void *i, double t) { return S_OK; }
static HRESULT STDCALL p_get_pre(void *i, double *d) { if (d) *d = 0; return S_OK; }
static HRESULT STDCALL p_get_rate(void *i, double *d) { if (d) *d = 1.0; return S_OK; }
static HRESULT STDCALL p_can(void *i, LONG *b) { if (b) *b = -1; return S_OK; }
static const void *vt_position[] = {
    qi, addref, release, d_count, d_info, d_ids, d_invoke,
    p_duration, p_put_cur, p_get_cur, p_get_stop, p_put_dbl, p_get_pre, p_put_dbl, p_put_dbl, p_get_rate, p_can, p_can,
};

/* ---- IMediaSeeking (times in 100 ns) ---- */

#define TO100NS(g, f) ((g)->rate ? (LONGLONG)((double)(f) * 10000000.0 / (double)(g)->rate) : 0)
static HRESULT STDCALL s_caps(void *i, DWORD *c) { if (c) *c = 0x2F; return S_OK; }   /* seek forward/backward/absolute, get current, stop, duration */
static HRESULT STDCALL s_check(void *i, DWORD *c) { return S_OK; }
static HRESULT STDCALL s_isfmt(void *i, const GUID *f) { return geq(f, &TIME_FORMAT_MEDIA_TIME) ? S_OK : S_FALSE; }
static HRESULT STDCALL s_pref(void *i, GUID *f) { if (f) *f = TIME_FORMAT_MEDIA_TIME; return S_OK; }
static HRESULT STDCALL s_gettf(void *i, GUID *f) { if (f) *f = TIME_FORMAT_MEDIA_TIME; return S_OK; }
static HRESULT STDCALL s_isusing(void *i, const GUID *f) { return geq(f, &TIME_FORMAT_MEDIA_TIME) ? S_OK : S_FALSE; }
static HRESULT STDCALL s_settf(void *i, const GUID *f) { return geq(f, &TIME_FORMAT_MEDIA_TIME) ? S_OK : E_FAIL; }
static HRESULT STDCALL s_dur(void *i, LONGLONG *d) { G *g = self(i); if (!d) return E_POINTER; *d = TO100NS(g, g->total); return S_OK; }
static HRESULT STDCALL s_cur(void *i, LONGLONG *d) { G *g = self(i); if (!d) return E_POINTER; *d = TO100NS(g, cur_frames(g)); return S_OK; }
static HRESULT STDCALL s_conv(void *i, LONGLONG *t, const GUID *tf, DWORD slo, LONG shi, const GUID *sf) { if (t) *t = ((LONGLONG)shi << 32) | slo; return S_OK; }
static HRESULT STDCALL s_setpos(void *i, LONGLONG *cur, DWORD cflags, LONGLONG *stop, DWORD sflags) {
    G *g = self(i);
    if (cur && (cflags & 7) == 1) {                                   /* AM_SEEKING_AbsolutePositioning */
        double t = (double)*cur / 10000000.0;
        return p_put_cur(i, t);
    }
    (void)g;
    return S_OK;
}
static HRESULT STDCALL s_getpos(void *i, LONGLONG *cur, LONGLONG *stop) {
    G *g = self(i);
    if (cur) *cur = TO100NS(g, cur_frames(g));
    if (stop) *stop = TO100NS(g, g->total);
    return S_OK;
}
static HRESULT STDCALL s_avail(void *i, LONGLONG *e, LONGLONG *l) { G *g = self(i); if (e) *e = 0; if (l) *l = TO100NS(g, g->total); return S_OK; }
static HRESULT STDCALL s_setrate(void *i, double r) { return S_OK; }
static HRESULT STDCALL s_getrate(void *i, double *r) { if (r) *r = 1.0; return S_OK; }
static HRESULT STDCALL s_preroll(void *i, LONGLONG *p) { if (p) *p = 0; return S_OK; }
static const void *vt_seeking[] = {
    qi, addref, release,
    s_caps, s_check, s_isfmt, s_pref, s_gettf, s_isusing, s_settf, s_dur, s_dur /*GetStopPosition*/, s_cur, s_conv, s_setpos, s_getpos,
    s_avail, s_setrate, s_getrate, s_preroll,
};

/* ---- IBasicAudio ---- */

static HRESULT STDCALL a_put_vol(void *i, LONG v) { self(i)->volume = v > 0 ? 0 : v < -10000 ? -10000 : v; return S_OK; }
static HRESULT STDCALL a_get_vol(void *i, LONG *v) { if (!v) return E_POINTER; *v = self(i)->volume; return S_OK; }
static HRESULT STDCALL a_put_bal(void *i, LONG v) { return S_OK; }
static HRESULT STDCALL a_get_bal(void *i, LONG *v) { if (v) *v = 0; return S_OK; }
static const void *vt_audio[] = { qi, addref, release, d_count, d_info, d_ids, d_invoke, a_put_vol, a_get_vol, a_put_bal, a_get_bal };

/* ---- class factory ---- */

static HRESULT STDCALL f_qi(void *i, const GUID *iid, void **out) {
    if (!out) return E_POINTER;
    if (geq(iid, &IID_IUnknown) || geq(iid, &IID_IClassFactory)) { *out = i; return S_OK; }
    *out = NULL; return E_NOINTERFACE;
}
static ULONG STDCALL f_ref(void *i) { return 2; }
static HRESULT STDCALL f_create(void *i, void *outer, const GUID *iid, void **out) {
    G *g; HRESULT hr; int k;
    static const void **vts[IF_COUNT] = { vt_builder, vt_control, vt_event, vt_position, vt_seeking, vt_audio };
    if (!out) return E_POINTER;
    *out = NULL;
    if (outer) return CLASS_E_NOAGGREGATION;
    g = halloc(sizeof(G));
    if (!g) return E_OUTOFMEMORY;
    for (k = 0; k < IF_COUNT; k++) { g->ifs[k].vt = vts[k]; g->ifs[k].k = k; }
    g->ref = 1;
    g->hevent = CreateEventA(NULL, 1, 0, NULL);
    hr = qi(&g->ifs[0], iid, out);
    release(&g->ifs[0]);
    return hr;
}
static HRESULT STDCALL f_lock(void *i, BOOL l) { return S_OK; }
static const void *vt_factory[] = { f_qi, f_ref, f_ref, f_create, f_lock };
static const void *factory = vt_factory;

HRESULT STDCALL DllGetClassObject(const GUID *clsid, const GUID *iid, void **out) {
    if (!out) return E_POINTER;
    if (!geq(clsid, &CLSID_FilterGraph) && !geq(clsid, &CLSID_FilterGraphNoThread)) { *out = NULL; return CLASS_E_CLASSNOTAVAILABLE; }
    return f_qi(&factory, iid, out);
}
/* AMGetErrorTextA/W: demos link against them to show DirectShow errors; we give "Error 0xHHHHHHHH" */
static DWORD am_text(HRESULT hr, char *tmp) {
    static const char hex[] = "0123456789ABCDEF";
    const char *p = "Error 0x"; DWORD n = 0, i;
    while (*p) tmp[n++] = *p++;
    for (i = 0; i < 8; i++) tmp[n++] = hex[((DWORD)hr >> (28 - 4 * i)) & 15];
    tmp[n] = 0;
    return n;
}
DWORD STDCALL AMGetErrorTextA(HRESULT hr, char *buf, DWORD len) {
    char tmp[32]; DWORD n = am_text(hr, tmp);
    if (!buf || !len) return 0;
    if (n >= len) n = len - 1;
    for (DWORD i = 0; i < n; i++) buf[i] = tmp[i];
    buf[n] = 0;
    return n;
}
DWORD STDCALL AMGetErrorTextW(HRESULT hr, WORD *buf, DWORD len) {
    char tmp[32]; DWORD n = am_text(hr, tmp);
    if (!buf || !len) return 0;
    if (n >= len) n = len - 1;
    for (DWORD i = 0; i < n; i++) buf[i] = (BYTE)tmp[i];
    buf[n] = 0;
    return n;
}
HRESULT STDCALL DllCanUnloadNow(void) { return S_FALSE; }
BOOL STDCALL DllMain(void *h, DWORD reason, void *r) { return 1; }
