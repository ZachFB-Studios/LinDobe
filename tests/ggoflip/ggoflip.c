/* ggoflip.exe: GetGlyphOutlineW(GGO_GRAY8_BITMAP) with a vertical-flip MAT2 (1,0;0,-1), as TC Electronic's
 * Radar.vst3 (Audition's Loudness Radar Meter) builds its OpenGL font lists: Tahoma, CreateFontA(-size, ...,
 * weight 500/700, OUT_TT_PRECIS, ANTIALIASED_QUALITY), glyphs 0-255. Prints buffer size and metrics per case
 * and the total over 256 glyphs, flip vs identity. Build: x86_64-w64-mingw32-gcc -O2 -o ggoflip.exe ggoflip.c -lgdi32 */
#include <windows.h>
#include <stdio.h>
static MAT2 mat(int flip) { MAT2 m = {{0,1},{0,0},{0,0},{0,1}}; if (flip) { m.eM22.value = -1; m.eM22.fract = 0; } return m; }
int main(int argc, char **argv)
{
    HDC dc = CreateCompatibleDC(NULL);
    int sizes[] = {9, 12, 16, 24, 32};
    for (int s = 0; s < 5; s++) for (int w = 500; w <= 700; w += 200) {
        HFONT f = CreateFontA(-sizes[s], 0, 0, 0, w, 0, 0, 0, 0, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, "Tahoma");
        HGDIOBJ old = SelectObject(dc, f);
        for (int flip = 0; flip < 2; flip++) {
            MAT2 m = mat(flip); GLYPHMETRICS gm; unsigned long long tot = 0; DWORD mx = 0; int mxc = 0, err = 0;
            for (int c = 0; c < 256; c++) {
                DWORD n = GetGlyphOutlineW(dc, c, GGO_GRAY8_BITMAP, &gm, 0, NULL, &m);
                if (n == GDI_ERROR) { err++; continue; }
                tot += n; if (n > mx) { mx = n; mxc = c; }
            }
            GetGlyphOutlineW(dc, 'A', GGO_GRAY8_BITMAP, &gm, 0, NULL, &m);
            DWORD na = GetGlyphOutlineW(dc, 'A', GGO_GRAY8_BITMAP, &gm, 0, NULL, &m);
            printf("size %2d w%d %-8s total %10llu  max %8lu (c=%3d)  err %3d | 'A' %lu bytes box %ux%u origin %ld,%ld inc %d\n",
                   sizes[s], w, flip ? "flip" : "identity", tot, mx, mxc, err, na, gm.gmBlackBoxX, gm.gmBlackBoxY,
                   gm.gmptGlyphOrigin.x, gm.gmptGlyphOrigin.y, gm.gmCellIncX);
        }
        DeleteObject(SelectObject(dc, old));
    }
    return 0;
}
