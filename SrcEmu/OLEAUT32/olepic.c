/* OleLoadPicture for HX's OLEAUT32: decodes the picture of a stream (JPEG, GIF, BMP, PNG; stb_image) and returns an IPicture
   whose bitmap is a DIB section. Render() scales in this file (nearest neighbour, flips included) and copies by StretchDIBits
   at the size of the destination, as DGDI32 does not scale with negative sizes.
   Freestanding C (clang --target=i686-pc-windows-msvc, see build-linux/build-simple.sh): no C library. */
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef int BOOL;
typedef short SHORT;
typedef unsigned int UINT;
typedef void *HANDLE;
typedef void *HDC;
typedef void *HBITMAP;
typedef LONG HRESULT;
typedef unsigned long ULONG;

#define STDCALL __stdcall

typedef struct { DWORD d1; WORD d2, d3; BYTE d4[8]; } GUID;

typedef struct { LONG left, top, right, bottom; } RECT;
typedef struct { DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage;
                 LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant; } BITMAPINFOHEADER;
typedef struct { BITMAPINFOHEADER bmiHeader; DWORD bmiColors[1]; } BITMAPINFO;

#define S_OK 0
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_POINTER ((HRESULT)0x80004003L)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define CTL_E_INVALIDPICTURE ((HRESULT)0x800A01E1L)
#define PICTYPE_BITMAP 1
#define SRCCOPY 0x00CC0020

__declspec(dllimport) void *STDCALL GetProcessHeap(void);
__declspec(dllimport) void *STDCALL HeapAlloc(void *, DWORD, DWORD);
__declspec(dllimport) void *STDCALL HeapReAlloc(void *, DWORD, void *, DWORD);
__declspec(dllimport) BOOL STDCALL HeapFree(void *, DWORD, void *);
__declspec(dllimport) HDC STDCALL CreateCompatibleDC(HDC);
__declspec(dllimport) BOOL STDCALL DeleteDC(HDC);
__declspec(dllimport) BOOL STDCALL DeleteObject(void *);
__declspec(dllimport) HBITMAP STDCALL CreateDIBSection(HDC, const BITMAPINFO *, UINT, void **, HANDLE, DWORD);
__declspec(dllimport) int STDCALL StretchDIBits(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);

void *memcpy(void *d, const void *s, size_t n) { BYTE *a = d; const BYTE *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, size_t n) {
    BYTE *a = d; const BYTE *b = s;
    if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
void *memset(void *d, int c, size_t n) { BYTE *a = d; while (n--) *a++ = (BYTE)c; return d; }
int memcmp(const void *x, const void *y, size_t n) {
    const BYTE *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a - *b;
    return 0;
}

int _fltused = 1;

static void *mem_alloc(size_t n) { return HeapAlloc(GetProcessHeap(), 0, n ? n : 1); }
static void *mem_realloc(void *p, size_t n) { return p ? HeapReAlloc(GetProcessHeap(), 0, p, n ? n : 1) : mem_alloc(n); }
static void mem_free(void *p) { if (p) HeapFree(GetProcessHeap(), 0, p); }

#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_NO_SIMD
#define STBI_NO_THREAD_LOCALS
#define STBI_NO_FAILURE_STRINGS
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#define STBI_MALLOC(sz) mem_alloc(sz)
#define STBI_REALLOC(p, sz) mem_realloc(p, sz)
#define STBI_FREE(p) mem_free(p)
#define STBI_ASSERT(x) ((void)0)
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

/* ---- COM ---- */

typedef struct IStreamVtbl IStreamVtbl;
typedef struct { const IStreamVtbl *lpVtbl; } IStream;
struct IStreamVtbl {
    void *QueryInterface, *AddRef, *Release;
    HRESULT (STDCALL *Read)(IStream *, void *, ULONG, ULONG *);
};

typedef struct Pic Pic;
typedef struct PicVtbl {
    HRESULT (STDCALL *QueryInterface)(Pic *, const GUID *, void **);
    ULONG (STDCALL *AddRef)(Pic *);
    ULONG (STDCALL *Release)(Pic *);
    HRESULT (STDCALL *get_Handle)(Pic *, DWORD *);
    HRESULT (STDCALL *get_hPal)(Pic *, DWORD *);
    HRESULT (STDCALL *get_Type)(Pic *, SHORT *);
    HRESULT (STDCALL *get_Width)(Pic *, LONG *);
    HRESULT (STDCALL *get_Height)(Pic *, LONG *);
    HRESULT (STDCALL *Render)(Pic *, HDC, LONG, LONG, LONG, LONG, LONG, LONG, LONG, LONG, const RECT *);
    HRESULT (STDCALL *set_hPal)(Pic *, DWORD);
    HRESULT (STDCALL *get_CurDC)(Pic *, HDC *);
    HRESULT (STDCALL *SelectPicture)(Pic *, HDC, HDC *, DWORD *);
    HRESULT (STDCALL *get_KeepOriginalFormat)(Pic *, BOOL *);
    HRESULT (STDCALL *put_KeepOriginalFormat)(Pic *, BOOL);
    HRESULT (STDCALL *PictureChanged)(Pic *);
    HRESULT (STDCALL *SaveAsFile)(Pic *, void *, BOOL, LONG *);
    HRESULT (STDCALL *get_Attributes)(Pic *, DWORD *);
} PicVtbl;

struct Pic {
    const PicVtbl *lpVtbl;
    LONG ref;
    int w, h;               /* pixels */
    BYTE *bgra;             /* w*h*4, top-down */
    HBITMAP hbm;
    BOOL keep;
};

static const GUID IID_IUnknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID IID_IPicture = {0x7BF80980, 0xBF32, 0x101A, {0x8B, 0xBB, 0x00, 0xAA, 0x00, 0x30, 0x0C, 0xAB}};

static int guid_eq(const GUID *a, const GUID *b) { return memcmp(a, b, sizeof(GUID)) == 0; }

/* 96 dpi: 2540 hundredths of a millimetre per inch */
static LONG himetric(int px) { return (LONG)(((unsigned)px * 2540u + 48u) / 96u); }

static HRESULT STDCALL p_qi(Pic *p, const GUID *iid, void **out) {
    if (!out) return E_POINTER;
    if (guid_eq(iid, &IID_IUnknown) || guid_eq(iid, &IID_IPicture)) {
        p->lpVtbl->AddRef(p);
        *out = p;
        return S_OK;
    }
    *out = 0;
    return E_NOINTERFACE;
}
static ULONG STDCALL p_addref(Pic *p) { return (ULONG)++p->ref; }
static ULONG STDCALL p_release(Pic *p) {
    LONG r = --p->ref;
    if (r == 0) {
        if (p->hbm) DeleteObject(p->hbm);
        mem_free(p->bgra);
        mem_free(p);
    }
    return (ULONG)r;
}

static HBITMAP make_bitmap(Pic *p) {
    BITMAPINFO bi;
    void *bits = 0;
    HDC dc = CreateCompatibleDC(0);
    HBITMAP hb;
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = p->w;
    bi.bmiHeader.biHeight = -p->h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    hb = CreateDIBSection(dc, &bi, 0, &bits, 0, 0);
    if (hb && bits) memcpy(bits, p->bgra, (size_t)p->w * p->h * 4);
    if (dc) DeleteDC(dc);
    return hb;
}

static HRESULT STDCALL p_get_Handle(Pic *p, DWORD *h) {
    if (!h) return E_POINTER;
    if (!p->hbm) p->hbm = make_bitmap(p);
    *h = (DWORD)(unsigned long)p->hbm;
    return S_OK;
}
static HRESULT STDCALL p_get_hPal(Pic *p, DWORD *h) { if (!h) return E_POINTER; *h = 0; return S_OK; }
static HRESULT STDCALL p_get_Type(Pic *p, SHORT *t) { if (!t) return E_POINTER; *t = PICTYPE_BITMAP; return S_OK; }
static HRESULT STDCALL p_get_Width(Pic *p, LONG *v) { if (!v) return E_POINTER; *v = himetric(p->w); return S_OK; }
static HRESULT STDCALL p_get_Height(Pic *p, LONG *v) { if (!v) return E_POINTER; *v = himetric(p->h); return S_OK; }

/* The source rectangle is in HIMETRIC units with its origin at the lower left corner: the usual call
   Render(dc, 0, 0, cx, cy, 0, height, width, -height) shows the picture upright. A rectangle that runs the other way
   (negative extent in x, positive in y) flips. Negative sizes of the destination are not supported. */
static HRESULT STDCALL p_Render(Pic *p, HDC dc, LONG x, LONG y, LONG cx, LONG cy, LONG xs, LONG ys, LONG cxs, LONG cys, const RECT *wr) {
    BITMAPINFO bi;
    DWORD *buf;
    LONG hw = himetric(p->w), hh = himetric(p->h);
    double X0, X1, Y0, Y1;
    int i, j;
    if (!dc) return E_INVALIDARG;
    if (cx <= 0 || cy <= 0 || cx > 16384 || cy > 16384) return S_OK;
    if (cxs == 0 || cys == 0 || hw == 0 || hh == 0) return S_OK;
    buf = mem_alloc((size_t)cx * cy * 4);
    if (!buf) return E_OUTOFMEMORY;
    /* source edges in pixels, top-down */
    X0 = (double)xs * p->w / hw;
    X1 = (double)(xs + cxs) * p->w / hw;
    Y0 = p->h - (double)ys * p->h / hh;
    Y1 = p->h - (double)(ys + cys) * p->h / hh;
    for (j = 0; j < cy; j++) {
        double sy = Y0 + (Y1 - Y0) * (j + 0.5) / cy;
        int iy = (int)sy;
        const DWORD *row;
        if (sy < 0) iy = 0;
        if (iy >= p->h) iy = p->h - 1;
        row = (const DWORD *)p->bgra + (size_t)iy * p->w;
        for (i = 0; i < cx; i++) {
            double sx = X0 + (X1 - X0) * (i + 0.5) / cx;
            int ix = (int)sx;
            if (sx < 0) ix = 0;
            if (ix >= p->w) ix = p->w - 1;
            buf[(size_t)j * cx + i] = row[ix];
        }
    }
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = cx;
    bi.bmiHeader.biHeight = -cy;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    StretchDIBits(dc, x, y, cx, cy, 0, 0, cx, cy, buf, &bi, 0, SRCCOPY);
    mem_free(buf);
    return S_OK;
}
static HRESULT STDCALL p_set_hPal(Pic *p, DWORD h) { return S_OK; }
static HRESULT STDCALL p_get_CurDC(Pic *p, HDC *d) { if (!d) return E_POINTER; *d = 0; return S_OK; }
static HRESULT STDCALL p_SelectPicture(Pic *p, HDC d, HDC *o, DWORD *b) { return E_FAIL; }
static HRESULT STDCALL p_get_Keep(Pic *p, BOOL *k) { if (!k) return E_POINTER; *k = p->keep; return S_OK; }
static HRESULT STDCALL p_put_Keep(Pic *p, BOOL k) { p->keep = k; return S_OK; }
static HRESULT STDCALL p_Changed(Pic *p) { return S_OK; }
static HRESULT STDCALL p_Save(Pic *p, void *s, BOOL c, LONG *n) { return E_FAIL; }
static HRESULT STDCALL p_get_Attributes(Pic *p, DWORD *a) { if (!a) return E_POINTER; *a = 0; return S_OK; }

static const PicVtbl pic_vtbl = {
    p_qi, p_addref, p_release, p_get_Handle, p_get_hPal, p_get_Type, p_get_Width, p_get_Height, p_Render, p_set_hPal,
    p_get_CurDC, p_SelectPicture, p_get_Keep, p_put_Keep, p_Changed, p_Save, p_get_Attributes,
};

/* The whole stream: lSize bytes if given, else up to the end. */
static BYTE *read_stream(IStream *st, LONG lsize, size_t *n) {
    size_t cap = lsize > 0 ? (size_t)lsize : 65536, len = 0;
    BYTE *buf = mem_alloc(cap);
    if (!buf) return 0;
    for (;;) {
        ULONG got = 0, want;
        HRESULT hr;
        if (len == cap) {
            if (lsize > 0) break;
            cap *= 2;
            buf = mem_realloc(buf, cap);
            if (!buf) return 0;
        }
        want = (ULONG)(cap - len);
        if (want > 1u << 20) want = 1u << 20;
        hr = st->lpVtbl->Read(st, buf + len, want, &got);
        if (hr < 0 || got == 0) break;
        len += got;
    }
    *n = len;
    return buf;
}

HRESULT STDCALL OleLoadPicture(IStream *st, LONG lsize, BOOL runmode, const GUID *riid, void **out) {
    BYTE *data, *px;
    size_t n = 0, i;
    int w, h, comp;
    Pic *p;
    HRESULT hr;
    if (!out) return E_POINTER;
    *out = 0;
    if (!st || !riid) return E_INVALIDARG;
    data = read_stream(st, lsize, &n);
    if (!data) return E_OUTOFMEMORY;
    px = stbi_load_from_memory(data, (int)n, &w, &h, &comp, 4);
    mem_free(data);
    if (!px || w <= 0 || h <= 0) { mem_free(px); return CTL_E_INVALIDPICTURE; }
    p = mem_alloc(sizeof(Pic));
    if (!p) { mem_free(px); return E_OUTOFMEMORY; }
    memset(p, 0, sizeof *p);
    p->lpVtbl = &pic_vtbl;
    p->ref = 1;
    p->w = w;
    p->h = h;
    p->bgra = px;
    p->keep = 1;
    for (i = 0; i < (size_t)w * h; i++) {      /* RGBA -> BGRA */
        BYTE t = px[i * 4];
        px[i * 4] = px[i * 4 + 2];
        px[i * 4 + 2] = t;
    }
    hr = p->lpVtbl->QueryInterface(p, riid, out);
    p->lpVtbl->Release(p);
    return hr;
}
