/* 0212 check: update regions after repeated invalidations must be the same as without the patch (and Windows).
 * Every scenario invalidates the same rectangles more than once (the repeats are what the patch skips), then
 * changes something that shrinks/moves/reshapes regions, invalidates again and prints the result.
 * Build: x86_64-w64-mingw32-gcc -O2 -o invaltest.exe invaltest.c -lgdi32 -luser32 */
#include <windows.h>
#include <stdio.h>

static HWND top, child, child2;

static void dump(const char *what, HWND h)
{
    HRGN rgn = CreateRectRgn(0, 0, 0, 0);
    int type = GetUpdateRgn(h, rgn, FALSE);
    RECT box; GetRgnBox(rgn, &box);
    DWORD size = GetRegionData(rgn, 0, NULL);
    RGNDATA *data = malloc(size);
    GetRegionData(rgn, size, data);
    printf("%-34s %-6s type %d rects %lu box (%ld,%ld)-(%ld,%ld):", what, h == top ? "top" : h == child ? "child" : "child2",
           type, data->rdh.nCount, box.left, box.top, box.right, box.bottom);
    RECT *r = (RECT *)data->Buffer;
    for (DWORD i = 0; i < data->rdh.nCount && i < 8; i++) printf(" [%ld,%ld,%ld,%ld]", r[i].left, r[i].top, r[i].right, r[i].bottom);
    printf("\n");
    free(data); DeleteObject(rgn);
}

static void inval(HWND h, int l, int t, int r, int b, UINT flags, int times)
{
    RECT rc = { l, t, r, b };
    for (int i = 0; i < times; i++) RedrawWindow(h, &rc, NULL, flags);
}

static void validate_all(void)
{
    ValidateRect(top, NULL); ValidateRect(child, NULL); ValidateRect(child2, NULL);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { return DefWindowProcA(h, m, w, l); }

int main(void)
{
    WNDCLASSA wc = { 0 }; wc.lpfnWndProc = proc; wc.hInstance = GetModuleHandleA(NULL); wc.lpszClassName = "invaltest";
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    RegisterClassA(&wc);
    top = CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, "invaltest", "invaltest", WS_OVERLAPPEDWINDOW, 100, 100, 400, 300,
                          NULL, NULL, NULL, NULL);
    ShowWindow(top, SW_SHOWNOACTIVATE);  /* visible (hidden windows get no update region), without taking focus */
    child = CreateWindowA("invaltest", NULL, WS_CHILD | WS_VISIBLE, 10, 10, 150, 100, top, NULL, NULL, NULL);
    child2 = CreateWindowA("invaltest", NULL, WS_CHILD | WS_VISIBLE, 200, 10, 150, 100, top, NULL, NULL, NULL);
    UpdateWindow(top); validate_all();

    /* 1. repeats, then validate part, then the same invalidation again must come back */
    inval(top, 20, 120, 80, 160, RDW_INVALIDATE, 3); dump("1 repeated", top);
    ValidateRect(top, NULL); dump("1 validated", top);
    inval(top, 20, 120, 80, 160, RDW_INVALIDATE, 2); dump("1 again after validate", top);
    { RECT v = { 20, 120, 50, 160 }; ValidateRect(top, &v); } dump("1 partial validate", top);
    inval(top, 20, 120, 80, 160, RDW_INVALIDATE, 2); dump("1 again after partial", top);
    validate_all();

    /* 2. rectangle inside an earlier one, whole window, then smaller ones */
    inval(top, 0, 0, 300, 200, RDW_INVALIDATE, 1); inval(top, 10, 10, 50, 50, RDW_INVALIDATE, 2); dump("2 inside earlier", top);
    BeginPaint(top, &(PAINTSTRUCT){0}); EndPaint(top, &(PAINTSTRUCT){0});
    RedrawWindow(top, NULL, NULL, RDW_INVALIDATE); inval(top, 10, 10, 50, 50, RDW_INVALIDATE, 2); dump("2 whole then inside", top);
    { PAINTSTRUCT ps; BeginPaint(top, &ps); EndPaint(top, &ps); } dump("2 after BeginPaint", top);
    inval(top, 10, 10, 50, 50, RDW_INVALIDATE, 2); dump("2 again after BeginPaint", top);
    validate_all();

    /* 3. propagation to children (no WS_CLIPCHILDREN), child validates, parent invalidates again */
    inval(top, 0, 0, 400, 150, RDW_INVALIDATE | RDW_ERASE, 2); dump("3 parent inval", child); dump("3 parent inval", top);
    ValidateRect(child, NULL); dump("3 child validated", child);
    inval(top, 0, 0, 400, 150, RDW_INVALIDATE | RDW_ERASE, 2); dump("3 parent again -> child", child);
    validate_all();

    /* 4. erase flag cleared without validation (RDW_ERASENOW), then the same invalidation */
    inval(child, 0, 0, 50, 50, RDW_INVALIDATE | RDW_ERASE, 2); RedrawWindow(child, NULL, NULL, RDW_ERASENOW);
    inval(child, 0, 0, 50, 50, RDW_INVALIDATE | RDW_ERASE, 2); dump("4 after ERASENOW", child);
    validate_all();

    /* 5. move / resize between repeats */
    inval(child2, 0, 0, 140, 90, RDW_INVALIDATE, 2); SetWindowPos(child2, NULL, 0, 0, 60, 40, SWP_NOMOVE | SWP_NOZORDER);
    dump("5 shrunk", child2);
    SetWindowPos(child2, NULL, 0, 0, 150, 100, SWP_NOMOVE | SWP_NOZORDER | SWP_NOREDRAW); ValidateRect(child2, NULL);
    inval(child2, 0, 0, 140, 90, RDW_INVALIDATE, 2); dump("5 regrown, invalidated again", child2);
    validate_all();

    /* 6. hide / show between repeats */
    inval(child, 5, 5, 40, 40, RDW_INVALIDATE, 2); ShowWindow(child, SW_HIDE); inval(child, 5, 5, 40, 40, RDW_INVALIDATE, 2);
    ShowWindow(child, SW_SHOWNA); ValidateRect(child, NULL); inval(child, 5, 5, 40, 40, RDW_INVALIDATE, 2); dump("6 hide/show", child);
    validate_all();

    /* 7. scroll between repeats */
    inval(top, 200, 200, 260, 260, RDW_INVALIDATE, 2); ScrollWindowEx(top, 0, -30, NULL, NULL, NULL, NULL, SW_INVALIDATE);
    inval(top, 200, 200, 260, 260, RDW_INVALIDATE, 2); dump("7 scroll", top);
    validate_all();

    /* 8. window region between repeats */
    inval(child2, 0, 0, 100, 100, RDW_INVALIDATE, 2); ValidateRect(child2, NULL);
    SetWindowRgn(child2, CreateRectRgn(0, 0, 50, 50), TRUE); ValidateRect(child2, NULL);
    inval(child2, 0, 0, 100, 100, RDW_INVALIDATE, 2); dump("8 window region", child2);

    /* 9. SetCursor (0213): previous cursor returned for repeats */
    HCURSOR a = LoadCursorA(NULL, (LPCSTR)IDC_ARROW), b = LoadCursorA(NULL, (LPCSTR)IDC_IBEAM);
    SetCursor(a); HCURSOR p1 = SetCursor(a), p2 = SetCursor(b), p3 = SetCursor(b), p4 = SetCursor(a);
    printf("9 SetCursor prev: same=%d %s %s %s %s, GetCursor==arrow %d\n", p1 == a, p1 == a ? "a" : "?", p2 == a ? "a" : "?",
           p3 == b ? "b" : "?", p4 == b ? "b" : "?", GetCursor() == a);

    DestroyWindow(top);
    return 0;
}
