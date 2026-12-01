/* dirwatch.c: does a directory watch see a file created in that directory?
 * Premiere 2027's Production panel did not list a project made inside the Production folder (2026-11-21);
 * Premiere keeps that panel current from directory-change notifications.
 * Checks ReadDirectoryChangesW (overlapped, like an app's watcher thread) and FindFirstChangeNotification,
 * each for a file made by this process. Build: x86_64-w64-mingw32-gcc -O1 -o dirwatch.exe dirwatch.c
 * Run: wine dirwatch.exe C:\\some\\dir   (prints PASS/FAIL per check, exit code = failures) */
#include <windows.h>
#include <stdio.h>

static void make_file(const WCHAR *dir, const WCHAR *name)
{
    WCHAR path[MAX_PATH]; HANDLE h;
    swprintf(path, MAX_PATH, L"%s\\%s", dir, name);
    h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(h, "x", 1, &n, NULL); CloseHandle(h); }
}

static void remove_file(const WCHAR *dir, const WCHAR *name)
{
    WCHAR path[MAX_PATH];
    swprintf(path, MAX_PATH, L"%s\\%s", dir, name);
    DeleteFileW(path);
}

int wmain(int argc, WCHAR **argv)
{
    const WCHAR *dir = argc > 1 ? argv[1] : L".";
    int fails = 0;

    /* 1: ReadDirectoryChangesW, overlapped, file names */
    {
        HANDLE d = CreateFileW(dir, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        DWORD buf[1024], got = 0; OVERLAPPED ov = {0}; BOOL ok;
        ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
        ok = ReadDirectoryChangesW(d, buf, sizeof(buf), FALSE,
                                   FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_LAST_WRITE, NULL, &ov, NULL);
        make_file(dir, L"dirwatch_a.tmp");
        if (ok && WaitForSingleObject(ov.hEvent, 3000) == WAIT_OBJECT_0 && GetOverlappedResult(d, &ov, &got, FALSE) && got)
        {
            FILE_NOTIFY_INFORMATION *fni = (FILE_NOTIFY_INFORMATION *)buf;
            wprintf(L"PASS ReadDirectoryChangesW: action %lu %.*s\n", fni->Action, (int)(fni->FileNameLength / 2), fni->FileName);
        }
        else { wprintf(L"FAIL ReadDirectoryChangesW (start %d, error %lu)\n", ok, GetLastError()); fails++; }
        CancelIo(d); CloseHandle(ov.hEvent); CloseHandle(d);
        remove_file(dir, L"dirwatch_a.tmp");
    }

    /* 2: FindFirstChangeNotification */
    {
        HANDLE n = FindFirstChangeNotificationW(dir, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME);
        make_file(dir, L"dirwatch_b.tmp");
        if (n != INVALID_HANDLE_VALUE && WaitForSingleObject(n, 3000) == WAIT_OBJECT_0)
            wprintf(L"PASS FindFirstChangeNotification\n");
        else { wprintf(L"FAIL FindFirstChangeNotification (error %lu)\n", GetLastError()); fails++; }
        if (n != INVALID_HANDLE_VALUE) FindCloseChangeNotification(n);
        remove_file(dir, L"dirwatch_b.tmp");
    }
    /* 3: ReadDirectoryChangesW on the parent with the whole tree, through an I/O completion port;
     * the file goes into a subfolder (a Production folder watched from above) */
    {
        WCHAR sub[MAX_PATH]; HANDLE d, port; DWORD buf[1024], got = 0; ULONG_PTR key; OVERLAPPED ov = {0}, *pov; BOOL ok;
        swprintf(sub, MAX_PATH, L"%s\\dirwatch_sub", dir); CreateDirectoryW(sub, NULL);
        d = CreateFileW(dir, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        port = CreateIoCompletionPort(d, NULL, 7, 1);
        ok = ReadDirectoryChangesW(d, buf, sizeof(buf), TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME
                                   | FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE, NULL, &ov, NULL);
        make_file(sub, L"dirwatch_c.tmp");
        if (ok && GetQueuedCompletionStatus(port, &got, &key, &pov, 3000) && got)
        {
            FILE_NOTIFY_INFORMATION *fni = (FILE_NOTIFY_INFORMATION *)buf;
            wprintf(L"PASS subtree + completion port: action %lu %.*s\n", fni->Action, (int)(fni->FileNameLength / 2), fni->FileName);
        }
        else { wprintf(L"FAIL subtree + completion port (start %d, got %lu, error %lu)\n", ok, got, GetLastError()); fails++; }
        CancelIo(d); CloseHandle(d); CloseHandle(port);
        remove_file(sub, L"dirwatch_c.tmp"); RemoveDirectoryW(sub);
    }
    /* 4: the whole tree with an event (no completion port), file in a subfolder */
    {
        WCHAR sub[MAX_PATH]; HANDLE d; DWORD buf[1024], got = 0; OVERLAPPED ov = {0}; BOOL ok;
        swprintf(sub, MAX_PATH, L"%s\\dirwatch_sub", dir); CreateDirectoryW(sub, NULL);
        d = CreateFileW(dir, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        ov.hEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
        ok = ReadDirectoryChangesW(d, buf, sizeof(buf), TRUE, FILE_NOTIFY_CHANGE_FILE_NAME, NULL, &ov, NULL);
        make_file(sub, L"dirwatch_d.tmp");
        if (ok && WaitForSingleObject(ov.hEvent, 3000) == WAIT_OBJECT_0 && GetOverlappedResult(d, &ov, &got, FALSE) && got)
            wprintf(L"PASS subtree + event\n");
        else { wprintf(L"FAIL subtree + event (start %d, error %lu)\n", ok, GetLastError()); fails++; }
        CancelIo(d); CloseHandle(ov.hEvent); CloseHandle(d);
        remove_file(sub, L"dirwatch_d.tmp"); RemoveDirectoryW(sub);
    }

    /* 5: completion port, this folder only, file in this folder */
    {
        HANDLE d, port; DWORD buf[1024], got = 0; ULONG_PTR key; OVERLAPPED ov = {0}, *pov; BOOL ok;
        d = CreateFileW(dir, FILE_LIST_DIRECTORY, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, NULL);
        port = CreateIoCompletionPort(d, NULL, 7, 1);
        ok = ReadDirectoryChangesW(d, buf, sizeof(buf), FALSE, FILE_NOTIFY_CHANGE_FILE_NAME, NULL, &ov, NULL);
        make_file(dir, L"dirwatch_e.tmp");
        if (ok && GetQueuedCompletionStatus(port, &got, &key, &pov, 3000) && got)
            wprintf(L"PASS completion port, one folder\n");
        else { wprintf(L"FAIL completion port, one folder (start %d, got %lu, error %lu)\n", ok, got, GetLastError()); fails++; }
        CancelIo(d); CloseHandle(d); CloseHandle(port);
        remove_file(dir, L"dirwatch_e.tmp");
    }
    return fails;
}
