/* d2dleak.exe: does an HWND render target give its GPU memory back? (Audition's panels: 3025 render targets in a
 * session, GPU memory full at 7.8 GB, then VK_ERROR_INITIALIZATION_FAILED and black panels; 2026-11-19)
 *   d2dleak.exe <a|b> <count>
 * a: Release the render target, then DestroyWindow.  b: DestroyWindow first, then Release.
 * c: DestroyWindow and keep the render target (Audition's panels: one reference kept after the panel is gone);
 *    with d2d1 patch 0182 the GPU memory comes back when the next HWND render target is made. Every 50 rounds the
 *    kept targets are released (an app releasing them late); EndDraw on a kept one must return D2DERR_RECREATE_TARGET.
 * Each round: a 900x600 child of a host window, CreateHwndRenderTarget, Clear + FillRectangle + EndDraw, tear down.
 * Prints DXGI's local video memory usage of this process every 50 rounds (QueryVideoMemoryInfo; DXVK reports its
 * own allocations). Build: x86_64-w64-mingw32-g++ -O2 -o d2dleak.exe d2dleak.cpp -ld2d1 -ldxgi -luser32 */
#include <windows.h>
#include <d2d1.h>
#include <dxgi1_4.h>
#include <stdio.h>
#include <stdlib.h>

static UINT64 vram()
{
    IDXGIFactory4 *f; IDXGIAdapter1 *a; IDXGIAdapter3 *a3; DXGI_QUERY_VIDEO_MEMORY_INFO i = {};
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory4), (void **)&f))) return 0;
    f->EnumAdapters1(0, &a); a->QueryInterface(__uuidof(IDXGIAdapter3), (void **)&a3);
    a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &i);
    a3->Release(); a->Release(); f->Release();
    return i.CurrentUsage;
}

static void pump() { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); } }

int main(int argc, char **argv)
{
    char mode = argc > 1 ? argv[1][0] : 'a';
    int n = argc > 2 ? atoi(argv[2]) : 300;
    SetProcessDPIAware();
    WNDCLASSW wc = {}; wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(0); wc.lpszClassName = L"d2dleak";
    RegisterClassW(&wc);
    HWND host = CreateWindowW(L"d2dleak", L"d2dleak", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 50, 50, 1000, 700, 0, 0, 0, 0);
    ID2D1Factory *fac;
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory), 0, (void **)&fac);
    printf("mode %c, %d rounds; start %llu MB\n", mode, n, vram() >> 20); fflush(stdout);
    ID2D1HwndRenderTarget *kept[64]; int nkept = 0;
    for (int r = 1; r <= n; r++) {
        HWND w = CreateWindowW(L"d2dleak", L"", WS_CHILD | WS_VISIBLE, 10, 10, 900, 600, host, 0, 0, 0);
        ID2D1HwndRenderTarget *rt = 0;
        HRESULT hr = fac->CreateHwndRenderTarget(D2D1::RenderTargetProperties(),
                                                 D2D1::HwndRenderTargetProperties(w, D2D1::SizeU(900, 600)), &rt);
        if (FAILED(hr)) { printf("round %d: CreateHwndRenderTarget %08lx\n", r, hr); break; }
        ID2D1SolidColorBrush *b; rt->CreateSolidColorBrush(D2D1::ColorF(0.2f, 0.6f, 0.9f), &b);
        rt->BeginDraw(); rt->Clear(D2D1::ColorF(0.1f, 0.1f, 0.1f)); rt->FillRectangle(D2D1::RectF(50, 50, 400, 300), b);
        hr = rt->EndDraw();
        b->Release();
        if (mode == 'c') {
            DestroyWindow(w); pump(); kept[nkept++] = rt;
            if (nkept == 50) {
                rt = kept[0];       /* a late draw on a target whose window is gone: no crash, RECREATE_TARGET */
                rt->BeginDraw(); rt->Clear(D2D1::ColorF(0, 0, 0)); hr = rt->EndDraw();
                if (hr != (HRESULT)D2DERR_RECREATE_TARGET) printf("round %d: EndDraw on a dead window %08lx\n", r, hr);
                for (int i = 0; i < nkept; i++) kept[i]->Release();
                nkept = 0;
            }
        }
        else if (mode == 'b') { DestroyWindow(w); pump(); rt->Release(); }
        else { rt->Release(); DestroyWindow(w); }
        pump();
        if (r % 50 == 0) { printf("round %d: %llu MB\n", r, vram() >> 20); fflush(stdout); }
    }
    Sleep(1500); pump();
    printf("end %llu MB\n", vram() >> 20);
    fac->Release(); DestroyWindow(host);
    return 0;
}
