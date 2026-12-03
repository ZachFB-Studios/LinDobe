/* isvisible-timing.c: time per call of GdipIsVisibleRect (3.25 and 0.98 px high) and GdipIsVisiblePoint on an ellipse
 * path clip, 20000 calls each. Windows 10 21H2: rect 0.053 / 0.050 us, point 0.027 us; Wine with 0190-0194: 0.124 / 0.113 / 0.114 us (before: rect 300 us, point 14 us).
 * Build: x86_64-w64-mingw32-gcc -O2 -o isvisible-timing.exe isvisible-timing.c -lgdiplus */
#include <windows.h>
#include <stdio.h>
typedef struct { UINT32 v; void *cb; BOOL a, b; } SI; typedef float REAL;
int WINAPI GdiplusStartup(ULONG_PTR *, const SI *, void *);
int WINAPI GdipCreateBitmapFromScan0(INT, INT, INT, INT, BYTE *, void **);
int WINAPI GdipGetImageGraphicsContext(void *, void **);
int WINAPI GdipCreatePath(INT, void **);
int WINAPI GdipAddPathEllipse(void *, REAL, REAL, REAL, REAL);
int WINAPI GdipSetClipPath(void *, void *, INT);
int WINAPI GdipIsVisibleRect(void *, REAL, REAL, REAL, REAL, BOOL *);
int WINAPI GdipIsVisiblePoint(void *, REAL, REAL, BOOL *);
int main(void)
{
    SI in = {1}; ULONG_PTR t; void *bmp, *g, *p; BOOL r; LARGE_INTEGER f, a, b; int i, k;
    GdiplusStartup(&t, &in, NULL); GdipCreateBitmapFromScan0(300, 300, 0, 0x26200a, NULL, &bmp);
    GdipGetImageGraphicsContext(bmp, &g); GdipCreatePath(0, &p); GdipAddPathEllipse(p, 20.3f, 30.7f, 250.1f, 190.6f);
    GdipSetClipPath(g, p, 0); QueryPerformanceFrequency(&f);
    for (k = 0; k < 3; k++) {
        QueryPerformanceCounter(&a);
        for (i = 0; i < 20000; i++) {
            REAL x = 10 + (i % 280), y = 10 + (i / 280) * 3.7f;
            if (k == 0) GdipIsVisibleRect(g, x, y, 5, 3.25f, &r);
            else if (k == 1) GdipIsVisibleRect(g, x, y, 5, 0.98f, &r);
            else GdipIsVisiblePoint(g, x, y, &r);
        }
        QueryPerformanceCounter(&b);
        printf("%-22s %.3f us/call\n", k == 0 ? "rect h=3.25" : k == 1 ? "rect h=0.98" : "point", (b.QuadPart - a.QuadPart) * 1e6 / f.QuadPart / 20000);
    }
    return 0;
}
