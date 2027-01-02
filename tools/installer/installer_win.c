/* Model Swap Framework Installer (Windows), by Slim Cognito (MIT): the launcher at the top of the mod's folder.
 *
 * Runs the installer (assets/Import Looks/import_looks.py) with OpenRAC's own Python, whose pages open in the web
 * browser; no console window. OpenRAC's folder (the one with python\pythonw.exe in it) is found:
 *   1. in assets/Import Looks/openrac-path.txt, which the mod writes at every start of the game;
 *   2. in the folders above this one (OpenRAC's data folder can sit inside its own);
 *   3. in the usual places the OpenRAC Launcher is installed;
 *   4. else the player is asked for it (a folder window), and it is written down for next time.
 * Its own arguments go on to the installer (--console, --all, ...).
 *
 * Built freestanding (no C runtime): clang --target=x86_64-pc-windows-msvc, lld-link /Brepro, the eyes icon from
 * installer.rc (tools/installer/build_win.sh). */
#include <stdint.h>

typedef uint16_t wchar;
#define MAX 1024

__declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(void* module, wchar* out, unsigned long size);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesW(const wchar* path);
__declspec(dllimport) void* __stdcall CreateFileW(const wchar* path, unsigned long access, unsigned long share,
                                                  void* security, unsigned long creation, unsigned long flags,
                                                  void* template_file);
__declspec(dllimport) int __stdcall ReadFile(void* file, void* data, unsigned long size, unsigned long* read,
                                             void* overlapped);
__declspec(dllimport) int __stdcall WriteFile(void* file, const void* data, unsigned long size,
                                              unsigned long* written, void* overlapped);
__declspec(dllimport) int __stdcall CloseHandle(void* handle);
__declspec(dllimport) wchar* __stdcall GetCommandLineW(void);
__declspec(dllimport) unsigned long __stdcall GetEnvironmentVariableW(const wchar* name, wchar* out, unsigned long size);
__declspec(dllimport) int __stdcall MultiByteToWideChar(unsigned cp, unsigned long flags, const char* s, int n,
                                                       wchar* out, int out_size);
__declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned cp, unsigned long flags, const wchar* s, int n,
                                                       char* out, int out_size, const char* fallback, int* used);
__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned code);
typedef struct { /* STARTUPINFOW */
    uint32_t cb;
    void* reserved;
    wchar *desktop, *title;
    uint32_t x, y, x_size, y_size, x_chars, y_chars, fill, flags;
    uint16_t show, reserved2;
    void *reserved3, *std_in, *std_out, *std_err;
} startup;
typedef struct { void *process, *thread; uint32_t process_id, thread_id; } process; /* PROCESS_INFORMATION */
__declspec(dllimport) int __stdcall CreateProcessW(const wchar* app, wchar* command, void* ps, void* ts, int inherit,
                                                   unsigned long flags, void* environment, const wchar* folder,
                                                   startup* si, process* pi);
__declspec(dllimport) int __stdcall MessageBoxW(void* owner, const wchar* text, const wchar* caption, unsigned type);
typedef struct { /* BROWSEINFOW */
    void* owner;
    void* root;
    wchar* display;
    const wchar* title;
    unsigned flags;
    void* callback;
    intptr_t param;
    int image;
} browse_info;
__declspec(dllimport) void* __stdcall SHBrowseForFolderW(browse_info* bi);
__declspec(dllimport) int __stdcall SHGetPathFromIDListW(void* idl, wchar* out);
__declspec(dllimport) long __stdcall CoInitializeEx(void* reserved, unsigned long flags);
__declspec(dllimport) void __stdcall CoTaskMemFree(void* p);

#define NAME L"Model Swap Framework Installer"

static int len(const wchar* s) {
    int n = 0;
    while (s[n]) n++;
    return n;
}
static int put(wchar* out, int at, const wchar* s) { /* s after out[0..at), kept inside MAX; the new length */
    while (*s && at < MAX - 1) out[at++] = *s++;
    out[at] = 0;
    return at;
}
static int is_file(const wchar* p) {
    unsigned long a = GetFileAttributesW(p);
    return a != 0xFFFFFFFFu && !(a & 0x10);
}
/* `dir` is OpenRAC's folder: python\pythonw.exe (or python.exe) in it. */
static int is_openrac(const wchar* dir) {
    wchar p[MAX];
    int n;
    if (!dir[0]) return 0;
    n = put(p, 0, dir);
    if (n && p[n - 1] != '\\') n = put(p, n, L"\\");
    if (is_file((put(p, n, L"python\\pythonw.exe"), p))) return 1;
    return is_file((put(p, n, L"python\\python.exe"), p));
}
/* A folder that holds OpenRAC's folder as "openrac" (the launcher's own folder) gives that one. */
static int openrac_in(wchar* dir) {
    wchar p[MAX];
    int n;
    if (is_openrac(dir)) return 1;
    n = put(p, 0, dir);
    if (n && p[n - 1] != '\\') n = put(p, n, L"\\");
    put(p, n, L"openrac");
    if (!is_openrac(p)) return 0;
    put(dir, 0, p);
    return 1;
}
static int read_note(const wchar* note, wchar* out) { /* its first line: UTF-8 (3.6.0), else the old console code page */
    char b[MAX * 3];
    unsigned long got = 0;
    int n, w;
    void* f = CreateFileW(note, 0x80000000 /* GENERIC_READ */, 1, 0, 3 /* OPEN_EXISTING */, 0, 0);
    out[0] = 0;
    if (f == (void*)(intptr_t)-1) return 0;
    ReadFile(f, b, sizeof b - 1, &got, 0);
    CloseHandle(f);
    for (n = 0; n < (int)got && b[n] != '\r' && b[n] != '\n'; n++) {}
    if (n == 0) return 0;
    w = MultiByteToWideChar(65001, 8 /* MB_ERR_INVALID_CHARS */, b, n, out, MAX - 1);
    if (w <= 0) w = MultiByteToWideChar(1 /* CP_OEMCP */, 0, b, n, out, MAX - 1);
    if (w <= 0) return 0;
    out[w] = 0;
    return 1;
}
static void write_note(const wchar* note, const wchar* dir) {
    char b[MAX * 3];
    unsigned long wrote;
    int n = WideCharToMultiByte(65001, 0, dir, len(dir), b, (int)sizeof b - 2, 0, 0);
    void* f;
    if (n <= 0) return;
    b[n++] = '\r', b[n++] = '\n';
    f = CreateFileW(note, 0x40000000 /* GENERIC_WRITE */, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0);
    if (f == (void*)(intptr_t)-1) return;
    WriteFile(f, b, (unsigned long)n, &wrote, 0);
    CloseHandle(f);
}

static const wchar* const PLACES[][2] = { /* an environment folder (or none), then the place under it */
    {L"ProgramFiles", L"\\OpenRAC Launcher"}, {L"ProgramFiles(x86)", L"\\OpenRAC Launcher"},
    {L"LOCALAPPDATA", L"\\Programs\\OpenRAC Launcher"}, {L"LOCALAPPDATA", L"\\OpenRAC Launcher"},
    {L"USERPROFILE", L"\\OpenRAC Launcher"}, {L"USERPROFILE", L"\\Desktop\\OpenRAC Launcher"},
    {L"USERPROFILE", L"\\Downloads\\OpenRAC Launcher"}, {0, L"C:\\OpenRAC Launcher"}, {0, L"C:\\Games\\OpenRAC Launcher"},
    {0, L"D:\\OpenRAC Launcher"}, {0, L"D:\\Games\\OpenRAC Launcher"}, {0, L"E:\\OpenRAC Launcher"},
    {0, L"E:\\Games\\OpenRAC Launcher"}};

static int find_openrac(const wchar* mod, wchar* out) {
    wchar p[MAX];
    int n, k, up;
    /* the folders above the mod's */
    n = put(p, 0, mod);
    for (up = 0; up < 12; up++) {
        while (n > 0 && p[n - 1] == '\\') n--;
        while (n > 0 && p[n - 1] != '\\') n--;
        if (n <= 0) break;
        p[n] = 0;
        put(out, 0, p);
        if (openrac_in(out)) return 1;
    }
    /* the usual places */
    for (k = 0; k < (int)(sizeof PLACES / sizeof *PLACES); k++) {
        n = 0;
        if (PLACES[k][0]) {
            n = (int)GetEnvironmentVariableW(PLACES[k][0], p, MAX);
            if (n <= 0 || n >= MAX - 64) continue;
        }
        put(p, n, PLACES[k][1]);
        put(out, 0, p);
        if (openrac_in(out)) return 1;
    }
    return 0;
}

static int ask_openrac(wchar* out) {
    static const wchar about[] =
        L"OpenRAC's own folder wasn't found.\n\n"
        L"The easy way: press Cancel, start Going Commando once from the OpenRAC Launcher with Model Swap Framework "
        L"turned on (the mod writes down where OpenRAC is), then run the installer again.\n\n"
        L"Or press OK and choose it now: the folder the OpenRAC Launcher is installed in (it has openrac-launcher.exe "
        L"and a folder called openrac in it). Right-click the launcher's shortcut and choose \"Open file location\" "
        L"to see where it is.";
    browse_info bi;
    wchar shown[MAX];
    void* idl;
    if (MessageBoxW(0, about, NAME, 0x41 /* MB_OKCANCEL | MB_ICONINFORMATION */) != 1) return 0;
    CoInitializeEx(0, 2 /* COINIT_APARTMENTTHREADED */);
    for (;;) {
        char* z = (char*)&bi;
        int k;
        for (k = 0; k < (int)sizeof bi; k++) z[k] = 0;
        bi.display = shown;
        bi.title = L"The OpenRAC Launcher's folder (or the openrac folder inside it)";
        bi.flags = 0x41 | 0x40; /* RETURNONLYFSDIRS | NEWDIALOGSTYLE */
        idl = SHBrowseForFolderW(&bi);
        if (!idl) return 0;
        out[0] = 0;
        SHGetPathFromIDListW(idl, out);
        CoTaskMemFree(idl);
        if (openrac_in(out)) return 1;
        if (MessageBoxW(0, L"That isn't OpenRAC's folder: it has no python folder with pythonw.exe in it. Try again?",
                        NAME, 0x31 /* MB_OKCANCEL | MB_ICONWARNING */) != 1)
            return 0;
    }
}

/* The command line's arguments after the program's own name. */
static const wchar* own_args(void) {
    const wchar* c = GetCommandLineW();
    if (*c == '"') {
        for (c++; *c && *c != '"'; c++) {}
        if (*c) c++;
    } else
        while (*c && *c != ' ' && *c != '\t') c++;
    while (*c == ' ' || *c == '\t') c++;
    return c;
}

void start(void) {
    static wchar mod[MAX], note[MAX], tool[MAX], openrac[MAX], exe[MAX], command[MAX * 4], home[MAX];
    startup si;
    process pi;
    const wchar* args = own_args();
    int n, k, console = 0;
    char* z = (char*)&si;
    n = (int)GetModuleFileNameW(0, mod, MAX);
    if (n <= 0 || n >= MAX - 64) ExitProcess(1);
    while (n > 0 && mod[n - 1] != '\\' && mod[n - 1] != '/') n--;
    mod[n] = 0; /* the mod's folder, with its separator */
    put(note, put(note, 0, mod), L"assets\\Import Looks\\openrac-path.txt");
    put(tool, put(tool, 0, mod), L"assets\\Import Looks\\import_looks.py");
    if (!is_file(tool)) {
        MessageBoxW(0, L"The installer's files aren't beside this launcher (assets\\Import Looks\\import_looks.py). "
                       L"Install Model Swap Framework again from the OpenRAC Launcher.", NAME, 0x10);
        ExitProcess(1);
    }
    if (!(read_note(note, openrac) && is_openrac(openrac))) {
        if (find_openrac(mod, openrac) || ask_openrac(openrac)) write_note(note, openrac);
        else ExitProcess(1);
    }
    for (k = 0; args[k]; k++) /* --console: the old way, in a console window */
        if (args[k] == '-' && args[k + 1] == '-' && args[k + 2] == 'c' && args[k + 3] == 'o' && args[k + 4] == 'n' &&
            args[k + 5] == 's')
            console = 1;
    n = put(exe, 0, openrac);
    if (n && exe[n - 1] != '\\') n = put(exe, n, L"\\");
    put(exe, n, console ? L"python\\python.exe" : L"python\\pythonw.exe");
    if (!is_file(exe)) put(exe, n, L"python\\python.exe"), console = 1;
    n = put(command, 0, L"\"");
    n = put(command, n, exe);
    n = put(command, n, L"\" -B \"");
    n = put(command, n, tool);
    n = put(command, n, L"\" --openrac \"");
    n = put(command, n, openrac);
    n = put(command, n, L"\"");
    if (*args) {
        n = put(command, n, L" ");
        n = put(command, n, args);
    }
    for (k = 0; k < (int)sizeof si; k++) z[k] = 0;
    si.cb = sizeof si;
    home[0] = 0;
    GetEnvironmentVariableW(L"USERPROFILE", home, MAX);
    if (!CreateProcessW(exe, command, 0, 0, 0, console ? 0x10 /* CREATE_NEW_CONSOLE */ : 0x08000000 /* CREATE_NO_WINDOW */,
                        0, home[0] ? home : 0, &si, &pi)) {
        MessageBoxW(0, L"OpenRAC's Python couldn't be started.", NAME, 0x10);
        ExitProcess(1);
    }
    CloseHandle(pi.thread);
    CloseHandle(pi.process);
    ExitProcess(0);
}
