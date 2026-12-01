/* shnotify.c: SHChangeNotifyRegister with SHCNRF_InterruptLevel must report a file made in the watched folder.
 * Premiere 2027 watches its Production folder this way (fSources 3, events 0x2001f; 2026-11-21) and showed no
 * project added there. Wine's shell32 only passed on SHChangeNotify calls made inside the same process.
 * Build: x86_64-w64-mingw32-gcc -municode -O1 -o shnotify.exe shnotify.c -lshell32 -lole32
 * Run: wine shnotify.exe C:\\some\\dir  (PASS/FAIL per check, exit code = failures) */
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>

#define WM_SHNOTIFY (WM_APP + 1)
static LONG last_event; static WCHAR last_path[MAX_PATH], last_path2[MAX_PATH];

static LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_SHNOTIFY)
    {
        LPITEMIDLIST *pidls = (LPITEMIDLIST *)wp;
        last_event = (LONG)lp;
        last_path[0] = last_path2[0] = 0;
        if (pidls[0]) SHGetPathFromIDListW(pidls[0], last_path);
        if (pidls[1]) SHGetPathFromIDListW(pidls[1], last_path2);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static BOOL wait_event(LONG want, const WCHAR *name)
{
    DWORD end = GetTickCount() + 3000; MSG m;
    last_event = 0;
    while (GetTickCount() < end)
    {
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
        if (last_event & want && wcsstr(last_path2[0] ? last_path2 : last_path, name)) return TRUE;
        MsgWaitForMultipleObjects(0, NULL, FALSE, 50, QS_ALLINPUT);
    }
    return FALSE;
}

static DWORD WINAPI maker(void *arg)   /* another thread, as another process would */
{
    const WCHAR *path = arg; HANDLE h;
    Sleep(300);
    h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    return 0;
}

int wmain(int argc, WCHAR **argv)
{
    const WCHAR *dir = argc > 1 ? argv[1] : L"C:\\";
    WCHAR f1[MAX_PATH], f2[MAX_PATH]; WNDCLASSW wc = {0}; HWND hwnd; SHChangeNotifyEntry e; ULONG id; int fails = 0;

    wc.lpfnWndProc = proc; wc.lpszClassName = L"shnotify"; RegisterClassW(&wc);
    hwnd = CreateWindowW(L"shnotify", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, NULL, NULL);
    e.pidl = ILCreateFromPathW(dir); e.fRecursive = FALSE;
    id = SHChangeNotifyRegister(hwnd, SHCNRF_InterruptLevel | SHCNRF_ShellLevel,
                                SHCNE_RENAMEITEM | SHCNE_CREATE | SHCNE_DELETE | SHCNE_MKDIR | SHCNE_RMDIR | SHCNE_RENAMEFOLDER,
                                WM_SHNOTIFY, 1, &e);
    swprintf(f1, MAX_PATH, L"%s\\shnotify_a.tmp", dir);
    swprintf(f2, MAX_PATH, L"%s\\shnotify_b.tmp", dir);

    CloseHandle(CreateThread(NULL, 0, maker, f1, 0, NULL));
    if (wait_event(SHCNE_CREATE, L"shnotify_a.tmp")) wprintf(L"PASS create\n");
    else { wprintf(L"FAIL create (last event %lx)\n", last_event); fails++; }

    MoveFileW(f1, f2);
    if (wait_event(SHCNE_RENAMEITEM, L"shnotify_b.tmp")) wprintf(L"PASS rename\n");
    else { wprintf(L"FAIL rename (last event %lx)\n", last_event); fails++; }

    DeleteFileW(f2);
    if (wait_event(SHCNE_DELETE, L"shnotify_b.tmp")) wprintf(L"PASS delete\n");
    else { wprintf(L"FAIL delete (last event %lx)\n", last_event); fails++; }

    SHChangeNotifyDeregister(id);
    CloseHandle(CreateThread(NULL, 0, maker, f1, 0, NULL));
    if (!wait_event(SHCNE_CREATE, L"shnotify_a.tmp")) wprintf(L"PASS nothing after deregister\n");
    else { wprintf(L"FAIL event after deregister\n"); fails++; }
    DeleteFileW(f1);
    return fails;
}
