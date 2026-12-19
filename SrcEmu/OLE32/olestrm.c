/* CreateStreamOnHGlobal / GetHGlobalFromStream for HX's OLE32: an IStream over a global memory block (the stream of the
   pictures that OleLoadPicture decodes). Freestanding C, see build-linux/build-simple.sh. */
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned long DWORD;
typedef long LONG;
typedef int BOOL;
typedef void *HANDLE;
typedef LONG HRESULT;
typedef unsigned long ULONG;
#define STDCALL __stdcall
typedef struct { DWORD d1; WORD d2, d3; BYTE d4[8]; } GUID;
typedef struct { DWORD lo; LONG hi; } LARGE;
typedef struct { DWORD lo; DWORD hi; } ULARGE;
typedef struct { DWORD lo, hi; } FILETIME;

#define S_OK 0
#define S_FALSE 1
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_POINTER ((HRESULT)0x80004003L)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_NOTIMPL ((HRESULT)0x80004001L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define STG_E_INVALIDFUNCTION ((HRESULT)0x80030001L)
#define STG_E_MEDIUMFULL ((HRESULT)0x80030070L)
#define STG_E_INVALIDPOINTER ((HRESULT)0x80030009L)
#define GMEM_MOVEABLE 2

typedef struct {
    WORD *pwcsName; DWORD type; ULARGE cbSize; FILETIME mtime, ctime, atime; DWORD grfMode, grfLocksSupported;
    GUID clsid; DWORD grfStateBits, reserved;
} STATSTG;

__declspec(dllimport) void *STDCALL GetProcessHeap(void);
__declspec(dllimport) void *STDCALL HeapAlloc(void *, DWORD, DWORD);
__declspec(dllimport) BOOL STDCALL HeapFree(void *, DWORD, void *);
__declspec(dllimport) HANDLE STDCALL GlobalAlloc(DWORD, DWORD);
__declspec(dllimport) HANDLE STDCALL GlobalReAlloc(HANDLE, DWORD, DWORD);
__declspec(dllimport) HANDLE STDCALL GlobalFree(HANDLE);
__declspec(dllimport) void *STDCALL GlobalLock(HANDLE);
__declspec(dllimport) BOOL STDCALL GlobalUnlock(HANDLE);
__declspec(dllimport) DWORD STDCALL GlobalSize(HANDLE);

int _fltused = 1;

typedef struct Stm Stm;
typedef struct {
    HRESULT (STDCALL *QueryInterface)(Stm *, const GUID *, void **);
    ULONG (STDCALL *AddRef)(Stm *);
    ULONG (STDCALL *Release)(Stm *);
    HRESULT (STDCALL *Read)(Stm *, void *, ULONG, ULONG *);
    HRESULT (STDCALL *Write)(Stm *, const void *, ULONG, ULONG *);
    HRESULT (STDCALL *Seek)(Stm *, LARGE, DWORD, ULARGE *);
    HRESULT (STDCALL *SetSize)(Stm *, ULARGE);
    HRESULT (STDCALL *CopyTo)(Stm *, Stm *, ULARGE, ULARGE *, ULARGE *);
    HRESULT (STDCALL *Commit)(Stm *, DWORD);
    HRESULT (STDCALL *Revert)(Stm *);
    HRESULT (STDCALL *LockRegion)(Stm *, ULARGE, ULARGE, DWORD);
    HRESULT (STDCALL *UnlockRegion)(Stm *, ULARGE, ULARGE, DWORD);
    HRESULT (STDCALL *Stat)(Stm *, STATSTG *, DWORD);
    HRESULT (STDCALL *Clone)(Stm *, Stm **);
} StmVtbl;

typedef struct { HANDLE hg; DWORD size; LONG refs; BOOL del; } Data;      /* shared by a stream and its clones */
struct Stm { const StmVtbl *lpVtbl; LONG ref; Data *d; DWORD pos; };

static const StmVtbl vtbl;

static const GUID IID_IUnknown = {0, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const GUID IID_ISequentialStream = {0x0C733A30, 0x2A1C, 0x11CE, {0xAD, 0xE5, 0x00, 0xAA, 0x00, 0x44, 0x77, 0x3D}};
static const GUID IID_IStream = {0x0000000C, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

static int guid_eq(const GUID *a, const GUID *b) {
    const BYTE *x = (const BYTE *)a, *y = (const BYTE *)b;
    int i;
    for (i = 0; i < (int)sizeof(GUID); i++) if (x[i] != y[i]) return 0;
    return 1;
}
static void copy(void *d, const void *s, DWORD n) { BYTE *a = d; const BYTE *b = s; while (n--) *a++ = *b++; }
static void zero(void *d, DWORD n) { BYTE *a = d; while (n--) *a++ = 0; }

static Stm *make(Data *d) {
    Stm *s = HeapAlloc(GetProcessHeap(), 0, sizeof(Stm));
    if (!s) return 0;
    s->lpVtbl = &vtbl;
    s->ref = 1;
    s->d = d;
    s->pos = 0;
    d->refs++;
    return s;
}

static HRESULT STDCALL s_qi(Stm *s, const GUID *iid, void **out) {
    if (!out) return E_POINTER;
    if (guid_eq(iid, &IID_IUnknown) || guid_eq(iid, &IID_ISequentialStream) || guid_eq(iid, &IID_IStream)) {
        s->ref++;
        *out = s;
        return S_OK;
    }
    *out = 0;
    return E_NOINTERFACE;
}
static ULONG STDCALL s_addref(Stm *s) { return (ULONG)++s->ref; }
static ULONG STDCALL s_release(Stm *s) {
    LONG r = --s->ref;
    if (r == 0) {
        Data *d = s->d;
        if (--d->refs == 0) {
            if (d->del && d->hg) GlobalFree(d->hg);
            HeapFree(GetProcessHeap(), 0, d);
        }
        HeapFree(GetProcessHeap(), 0, s);
    }
    return (ULONG)r;
}

/* the block grows to at least n bytes */
static HRESULT grow(Data *d, DWORD n) {
    if (n > GlobalSize(d->hg)) {
        HANDLE h = GlobalReAlloc(d->hg, n, GMEM_MOVEABLE);
        if (!h) return STG_E_MEDIUMFULL;
        d->hg = h;
    }
    return S_OK;
}

static HRESULT STDCALL s_read(Stm *s, void *buf, ULONG cb, ULONG *pread) {
    Data *d = s->d;
    DWORD n = 0;
    if (!buf) return STG_E_INVALIDPOINTER;
    if (s->pos < d->size) {
        BYTE *p = GlobalLock(d->hg);
        n = d->size - s->pos;
        if (n > cb) n = cb;
        if (p) copy(buf, p + s->pos, n); else n = 0;
        GlobalUnlock(d->hg);
        s->pos += n;
    }
    if (pread) *pread = n;
    return n == cb ? S_OK : S_FALSE;
}
static HRESULT STDCALL s_write(Stm *s, const void *buf, ULONG cb, ULONG *pw) {
    Data *d = s->d;
    BYTE *p;
    HRESULT hr;
    if (pw) *pw = 0;
    if (!buf) return STG_E_INVALIDPOINTER;
    if (cb == 0) return S_OK;
    hr = grow(d, s->pos + cb);
    if (hr) return hr;
    p = GlobalLock(d->hg);
    if (!p) return STG_E_MEDIUMFULL;
    if (s->pos > d->size) zero(p + d->size, s->pos - d->size);
    copy(p + s->pos, buf, cb);
    GlobalUnlock(d->hg);
    s->pos += cb;
    if (s->pos > d->size) d->size = s->pos;
    if (pw) *pw = cb;
    return S_OK;
}
static HRESULT STDCALL s_seek(Stm *s, LARGE move, DWORD origin, ULARGE *newpos) {
    long long base, np;
    if (origin == 0) base = 0;
    else if (origin == 1) base = s->pos;
    else if (origin == 2) base = s->d->size;
    else return STG_E_INVALIDFUNCTION;
    np = base + (((long long)move.hi << 32) | move.lo);
    if (np < 0) return STG_E_INVALIDFUNCTION;
    s->pos = (DWORD)np;
    if (newpos) { newpos->lo = s->pos; newpos->hi = 0; }
    return S_OK;
}
static HRESULT STDCALL s_setsize(Stm *s, ULARGE n) {
    Data *d = s->d;
    HRESULT hr;
    if (n.hi) return STG_E_MEDIUMFULL;
    hr = grow(d, n.lo);
    if (hr) return hr;
    if (n.lo > d->size) {
        BYTE *p = GlobalLock(d->hg);
        if (p) zero(p + d->size, n.lo - d->size);
        GlobalUnlock(d->hg);
    }
    d->size = n.lo;
    return S_OK;
}
static HRESULT STDCALL s_copyto(Stm *s, Stm *dst, ULARGE cb, ULARGE *pr, ULARGE *pw) {
    Data *d = s->d;
    DWORD n = 0, wr = 0;
    if (!dst) return STG_E_INVALIDPOINTER;
    if (s->pos < d->size) {
        BYTE *p = GlobalLock(d->hg);
        n = d->size - s->pos;
        if (!cb.hi && n > cb.lo) n = cb.lo;
        if (p) dst->lpVtbl->Write(dst, p + s->pos, n, &wr); else n = 0;
        GlobalUnlock(d->hg);
        s->pos += n;
    }
    if (pr) { pr->lo = n; pr->hi = 0; }
    if (pw) { pw->lo = wr; pw->hi = 0; }
    return S_OK;
}
static HRESULT STDCALL s_commit(Stm *s, DWORD f) { return S_OK; }
static HRESULT STDCALL s_revert(Stm *s) { return S_OK; }
static HRESULT STDCALL s_lock(Stm *s, ULARGE o, ULARGE c, DWORD t) { return STG_E_INVALIDFUNCTION; }
static HRESULT STDCALL s_stat(Stm *s, STATSTG *st, DWORD flag) {
    if (!st) return STG_E_INVALIDPOINTER;
    zero(st, sizeof *st);
    st->type = 2;                       /* STGTY_STREAM */
    st->cbSize.lo = s->d->size;
    st->grfMode = 2;                    /* STGM_READWRITE */
    return S_OK;
}
static HRESULT STDCALL s_clone(Stm *s, Stm **out) {
    Stm *c;
    if (!out) return STG_E_INVALIDPOINTER;
    c = make(s->d);
    if (!c) return E_OUTOFMEMORY;
    c->pos = s->pos;
    *out = c;
    return S_OK;
}

static const StmVtbl vtbl = {
    s_qi, s_addref, s_release, s_read, s_write, s_seek, s_setsize, s_copyto, s_commit, s_revert, s_lock, s_lock, s_stat, s_clone,
};

HRESULT STDCALL CreateStreamOnHGlobal(HANDLE hg, BOOL del, Stm **out) {
    Data *d;
    Stm *s;
    if (!out) return STG_E_INVALIDPOINTER;
    *out = 0;
    d = HeapAlloc(GetProcessHeap(), 0, sizeof(Data));
    if (!d) return E_OUTOFMEMORY;
    d->refs = 0;
    d->del = del;
    if (!hg) {
        hg = GlobalAlloc(GMEM_MOVEABLE, 0);
        d->del = 1;
        if (!hg) { HeapFree(GetProcessHeap(), 0, d); return E_OUTOFMEMORY; }
    }
    d->hg = hg;
    d->size = GlobalSize(hg);
    s = make(d);
    if (!s) { HeapFree(GetProcessHeap(), 0, d); return E_OUTOFMEMORY; }
    *out = s;
    return S_OK;
}

HRESULT STDCALL GetHGlobalFromStream(Stm *s, HANDLE *phg) {
    if (!s || !phg) return E_INVALIDARG;
    if (s->lpVtbl != &vtbl) return E_INVALIDARG;
    *phg = s->d->hg;
    return S_OK;
}
