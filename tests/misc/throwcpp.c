/* throwcpp.c: msvcp140's std::_Throw_Cpp_error(code) must throw a C++ exception (std::system_error), not abort.
 * Premiere 2027 called it after a failed vkAllocateMemory (2026-11-20) and Wine's stub aborted the thread, which
 * left Premiere hung. Build: x86_64-w64-mingw32-gcc -O1 -o throwcpp.exe throwcpp.c ; run: wine throwcpp.exe */
#include <windows.h>
#include <stdio.h>

static LONG CALLBACK handler(EXCEPTION_POINTERS *ep)
{
    EXCEPTION_RECORD *r = ep->ExceptionRecord;
    if (r->ExceptionCode == 0xE06D7363 && r->NumberParameters >= 3)
    {
        /* ExceptionInformation[2]: the throw info; its type list names the class (.?AVsystem_error@std@@ first) */
        ULONG_PTR base = r->NumberParameters >= 4 ? r->ExceptionInformation[3] : 0;
        const int *ti = (const int *)r->ExceptionInformation[2];
        const int *table = (const int *)(base + ti[3]);
        const int *type = (const int *)(base + table[1]);
        const char *name = (const char *)(base + type[1]) + 16;
        printf("PASS: C++ exception, type %s\n", name);
        fflush(stdout);
        ExitProcess(0);
    }
    printf("FAIL: exception %08lx\n", r->ExceptionCode);
    fflush(stdout);
    ExitProcess(1);
}

int main(void)
{
    HMODULE m = LoadLibraryA("msvcp140.dll");
    void (__cdecl *f)(int) = m ? (void *)GetProcAddress(m, "?_Throw_Cpp_error@std@@YAXH@Z") : NULL;
    if (!f) { printf("FAIL: no export\n"); return 1; }
    AddVectoredExceptionHandler(1, handler);
    f(1);   /* invalid argument */
    printf("FAIL: returned\n");
    return 1;
}
