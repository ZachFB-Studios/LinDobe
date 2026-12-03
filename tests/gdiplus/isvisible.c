/* isvisible.c: GdipIsVisibleRect / GdipIsVisiblePoint against a path clip, as Illustrator culls (patches 0190-0194).
 * Illustrator 2026 tests rects about 0.98 px high against its visible clip (an ellipse-like path intersected with
 * rects). When ceil(y) == ceil(y + h) the rounded rect is empty and 0114 built the whole clip as an HRGN for every
 * test: the UI thread sat at 100%.
 * The program runs a grid of tests (rects 0.98, 0, 0.5, 1 and 3.25 px high, a zero-width rect, points) on a path
 * clip, then after TranslateClip, a world transform, SetClipRect Replace, ResetClip and an Exclude clip, and prints a
 * checksum, the visible count per kind and the time per call for each pass, then single probes with no clip.
 * Windows 10 21H2 (19044): a rect that rounds (ceil of each edge) to zero width or height is never visible:
 *   probes  y=100.00 h=0.98:1 h=0:0 h=0.5:1 h=1:1 h=3.25:1 w=0:0 pt:1
 *           y=100.01 h=0.98:0 h=0:0 h=0.5:0 h=1:1 h=3.25:1 w=0:0 pt:1
 *           y=100.50 h=0.98:1 h=0:0 h=0.5:0 h=1:1 h=3.25:1 w=0:0 pt:1
 *           y=100.99 h=0.98:1 h=0:0 h=0.5:1 h=1:1 h=3.25:1 w=0:0 pt:1
 *   pass 3 (rect clip) checksum a366a0bb, pass 4 (no clip) checksum 61100b6d.
 * Wine before 0190 answered 1 for every probe above (and did the slow full-region build for the empty ones).
 * With 0190-0194 the probes and passes 3 and 4 match Windows exactly; on the curved clip (passes 0-2 and 5) Wine
 * differs from Windows by 0-0.1% of edge pixels, for points as well, which is how Wine turns the path into pixels
 * (unchanged by these patches). Points with a world transform (pass 2): Windows 13289, Wine before 0194 13256
 * (the world transform was applied twice), with 0194 13276.
 * Build: x86_64-w64-mingw32-gcc -O2 -o isvisible.exe isvisible.c -lgdiplus */
#include <windows.h>
#include <stdio.h>
#include <string.h>

typedef struct { UINT32 GdiplusVersion; void *DebugEventCallback; BOOL SuppressBackgroundThread, SuppressExternalCodecs; } GdiplusStartupInput;
typedef float REAL;
int WINAPI GdiplusStartup(ULONG_PTR *, const GdiplusStartupInput *, void *);
int WINAPI GdipCreateBitmapFromScan0(INT, INT, INT, INT, BYTE *, void **);
int WINAPI GdipGetImageGraphicsContext(void *, void **);
int WINAPI GdipCreatePath(INT, void **);
int WINAPI GdipAddPathEllipse(void *, REAL, REAL, REAL, REAL);
int WINAPI GdipAddPathRectangle(void *, REAL, REAL, REAL, REAL);
int WINAPI GdipSetClipPath(void *, void *, INT);
int WINAPI GdipSetClipRect(void *, REAL, REAL, REAL, REAL, INT);
int WINAPI GdipResetClip(void *);
int WINAPI GdipTranslateClip(void *, REAL, REAL);
int WINAPI GdipTranslateWorldTransform(void *, REAL, REAL, INT);
int WINAPI GdipScaleWorldTransform(void *, REAL, REAL, INT);
int WINAPI GdipResetWorldTransform(void *);
int WINAPI GdipIsVisibleRect(void *, REAL, REAL, REAL, REAL, BOOL *);
int WINAPI GdipIsVisiblePoint(void *, REAL, REAL, BOOL *);
#define PixelFormat32bppARGB 0x26200a
enum { Replace = 0, Intersect = 1, Exclude = 4 };

static unsigned long long calls;
static unsigned kinds[7];
static const char *kname[7] = {"h=0.98", "h=0", "h=0.5", "h=1", "h=3.25", "w=0,h=2", "point"};

/* FNV-1a over every answer, in a fixed order */
static unsigned run(void *g, unsigned *trues)
{
    static const REAL hs[] = {0.98f, 0.0f, 0.5f, 1.0f, 3.25f};
    unsigned h = 2166136261u; BOOL r; REAL x, y; int i;
    *trues = 0;
    for (y = -5.0f; y < 305.0f; y += 0.37f)
        for (x = -5.0f; x < 305.0f; x += 6.5f)
        {
            for (i = 0; i < 5; i++)
            {
                r = 2; GdipIsVisibleRect(g, x, y, 5.0f, hs[i], &r); calls++;
                h = (h ^ (unsigned)r) * 16777619u; *trues += r == TRUE; kinds[i] += r == TRUE;
            }
            r = 2; GdipIsVisibleRect(g, x, y, 0.0f, 2.0f, &r); calls++;      /* zero width */
            h = (h ^ (unsigned)r) * 16777619u; *trues += r == TRUE; kinds[5] += r == TRUE;
            r = 2; GdipIsVisiblePoint(g, x + 0.5f, y, &r); calls++;
            h = (h ^ (unsigned)r) * 16777619u; *trues += r == TRUE; kinds[6] += r == TRUE;
        }
    return h;
}

int main(void)
{
    GdiplusStartupInput in = {1, NULL, FALSE, FALSE};
    ULONG_PTR token; void *bmp, *g, *path; unsigned h, t, all = 2166136261u; int p;
    LARGE_INTEGER f, a, b;
    static const char *names[] = {"ellipse+rect path clip", "after TranslateClip(13.5, -7.25)",
        "world translate + scale", "SetClipRect Replace", "ResetClip (infinite)", "infinite minus ellipse (Exclude)"};

    GdiplusStartup(&token, &in, NULL);
    GdipCreateBitmapFromScan0(300, 300, 0, PixelFormat32bppARGB, NULL, &bmp);
    GdipGetImageGraphicsContext(bmp, &g);
    GdipCreatePath(0, &path);
    GdipAddPathEllipse(path, 20.3f, 30.7f, 250.1f, 190.6f);
    GdipAddPathRectangle(path, 100.2f, 10.4f, 40.0f, 260.9f);   /* overlapping figures: alternate fill makes holes */
    QueryPerformanceFrequency(&f);

    for (p = 0; p < 6; p++)
    {
        switch (p)
        {
        case 0: GdipSetClipPath(g, path, Replace); GdipSetClipRect(g, 0.0f, 15.5f, 290.0f, 250.0f, Intersect); break;
        case 1: GdipTranslateClip(g, 13.5f, -7.25f); break;
        case 2: GdipTranslateWorldTransform(g, 4.5f, 2.25f, 0); GdipScaleWorldTransform(g, 1.25f, 0.8f, 0); break;
        case 3: GdipResetWorldTransform(g); GdipSetClipRect(g, 50.25f, 60.75f, 120.5f, 80.5f, Replace); break;
        case 4: GdipResetClip(g); break;
        case 5: GdipSetClipPath(g, path, Exclude); break;
        }
        calls = 0; memset(kinds, 0, sizeof(kinds));
        QueryPerformanceCounter(&a);
        h = run(g, &t);
        QueryPerformanceCounter(&b);
        all = (all ^ h) * 16777619u;
        printf("pass %d %-34s checksum %08x  visible %6u / %llu  %.2f us/call\n", p, names[p], h, t, calls,
               (b.QuadPart - a.QuadPart) * 1e6 / f.QuadPart / calls);
        { int k; printf("       per kind (of %llu each):", calls / 7); for (k = 0; k < 7; k++) printf(" %s %u", kname[k], kinds[k]); printf("\n"); }
    }
    {   /* single probes with no clip: what each kind answers well inside the bitmap */
        static const REAL ys[] = {100.0f, 100.01f, 100.5f, 100.99f};
        static const REAL hh[] = {0.98f, 0.0f, 0.5f, 1.0f, 3.25f};
        BOOL r; int i, j;
        GdipResetClip(g);
        printf("probes, no clip, x=50 w=5:\n");
        for (j = 0; j < 4; j++)
        {
            printf("  y=%-7.2f", ys[j]);
            for (i = 0; i < 5; i++) { r = 2; GdipIsVisibleRect(g, 50.0f, ys[j], 5.0f, hh[i], &r); printf(" h=%-5.2f:%d", hh[i], r); }
            r = 2; GdipIsVisibleRect(g, 50.0f, ys[j], 0.0f, 2.0f, &r); printf(" w=0:%d", r);
            r = 2; GdipIsVisiblePoint(g, 50.5f, ys[j], &r); printf(" pt:%d\n", r);
        }
    }
    printf("all passes checksum %08x\n", all);
    return 0;
}
