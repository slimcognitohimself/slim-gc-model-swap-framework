/* Model Swap Framework: files inside the mod's own folder (its assets, its workspace). Nothing outside the
 * mod's folder is ever opened, but its OpenRAC data folder (the book of saves). The folder is the one the mod's library is in, two levels up
 * (<mod>/lib/<platform>/<library>), so it works wherever the launcher installed the mod.
 * Paths given to these functions are relative to the mod's folder, with '/', ASCII. Only files the
 * mod placed itself are ever deleted. */
#ifndef ARMOR_OVERHAUL_MOD_FILES_H
#define ARMOR_OVERHAUL_MOD_FILES_H
/* POSIX: include this (or define _GNU_SOURCE) before any system header, for dladdr. */

#include <stddef.h>
#include <stdint.h>

#define MF_PATH_MAX 1024

#ifdef _WIN32
/* kernel32, declared here so the build needs no Windows headers (and none of the C runtime). */
typedef uint16_t mf_char;
__declspec(dllimport) int __stdcall GetModuleHandleExW(unsigned long flags, const void* name, void** module);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameW(void* module, mf_char* out, unsigned long size);
__declspec(dllimport) int __stdcall CreateDirectoryW(const mf_char* path, void* security);
__declspec(dllimport) int __stdcall CopyFileW(const mf_char* from, const mf_char* to, int fail_if_exists);
__declspec(dllimport) int __stdcall DeleteFileW(const mf_char* path);
__declspec(dllimport) unsigned long __stdcall GetFileAttributesW(const mf_char* path);
__declspec(dllimport) void* __stdcall CreateFileW(const mf_char* path, unsigned long access, unsigned long share,
                                                  void* security, unsigned long creation, unsigned long flags,
                                                  void* template_file);
__declspec(dllimport) int __stdcall WriteFile(void* file, const void* data, unsigned long size, unsigned long* written,
                                              void* overlapped);
__declspec(dllimport) int __stdcall CloseHandle(void* handle);
__declspec(dllimport) int __stdcall ReadFile(void* file, void* data, unsigned long size, unsigned long* read,
                                             void* overlapped);
__declspec(dllimport) int __stdcall RemoveDirectoryW(const mf_char* path);
__declspec(dllimport) int __stdcall CreateHardLinkW(const mf_char* link, const mf_char* existing, void* security);
__declspec(dllimport) int __stdcall WideCharToMultiByte(unsigned cp, unsigned long flags, const mf_char* wide,
                                                       int wide_len, char* out, int out_size, const char* fallback,
                                                       int* used);
typedef struct { /* STARTUPINFOW */
    uint32_t cb;
    void* reserved;
    mf_char *desktop, *title;
    uint32_t x, y, x_size, y_size, x_chars, y_chars, fill, flags;
    uint16_t show, reserved2;
    void *reserved3, *std_in, *std_out, *std_err;
} mf_startup;
typedef struct { void *process, *thread; uint32_t process_id, thread_id; } mf_process; /* PROCESS_INFORMATION */
__declspec(dllimport) int __stdcall CreateProcessW(const mf_char* app, mf_char* command, void* process_security,
                                                   void* thread_security, int inherit, unsigned long flags,
                                                   void* environment, const mf_char* folder, mf_startup* startup,
                                                   mf_process* info);
#define MF_SEP '\\'
#else
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
typedef char mf_char;
#define MF_SEP '/'
#ifdef __APPLE__
extern int _NSGetExecutablePath(char* buf, uint32_t* bufsize); /* <mach-o/dyld.h> */
#endif
#endif

static mf_char g_mf_root[MF_PATH_MAX]; /* the mod's folder, ending in a separator */
static int g_mf_root_len;

/* Finds the mod's folder. Returns 1, or 0 when it can't. */
static int mf_init(void) {
    int n, ups = 0;
#ifdef _WIN32
    void* self = 0;
    /* FROM_ADDRESS (4) | UNCHANGED_REFCOUNT (2): the library this function is in. */
    if (!GetModuleHandleExW(6, (const void*)&mf_init, &self)) return 0;
    n = (int)GetModuleFileNameW(self, g_mf_root, MF_PATH_MAX);
    if (n <= 0 || n >= MF_PATH_MAX - 1) return 0;
#else
    Dl_info info;
    const char* p;
    if (!dladdr((const void*)&mf_init, &info) || !info.dli_fname) return 0;
    for (n = 0, p = info.dli_fname; p[n] && n < MF_PATH_MAX - 1; n++) g_mf_root[n] = p[n];
    if (p[n]) return 0;
#endif
    /* Drop the library's name, its platform folder and lib/. */
    while (n > 0 && ups < 3) {
        n--;
        if (g_mf_root[n] == '/' || g_mf_root[n] == '\\') ups++;
    }
    if (ups < 3) return 0;
    g_mf_root[++n] = 0; /* keep the separator */
    g_mf_root_len = n;
    return 1;
}

/* The mod's folder as classes.json names it: '/' between folders, ending in one. Returns its length, or 0 when
 * it can't be written so (not found, too long, not a full path, a '"', or on Windows a letter past ASCII, which
 * OpenRAC would read in the system's code page): then the levels' folders keep the files. */
static int mf_root_json(char* out, int max) {
    int k;
    if (!g_mf_root_len || g_mf_root_len >= max) return 0;
    for (k = 0; k < g_mf_root_len; k++) {
        unsigned c = (unsigned)g_mf_root[k];
#ifdef _WIN32
        if (c >= 128) return 0;
#endif
        if (c == '"' || c < 32) return 0;
        out[k] = c == '\\' ? '/' : (char)c;
    }
    out[k] = 0;
#ifdef _WIN32
    if (!((out[1] == ':' && out[2] == '/') || (out[0] == '/' && out[1] == '/'))) return 0;
#else
    if (out[0] != '/') return 0;
#endif
    return k;
}

/* The full path of `rel` into `out`. Returns 0 when it doesn't fit. */
static int mf_path(const char* rel, mf_char* out) {
    int i = 0, k;
    if (!g_mf_root_len) return 0;
    if (rel[0] != '/' && !(rel[0] && rel[1] == ':')) /* an absolute path (the mod's data folder) as it is */
        for (k = 0; k < g_mf_root_len; k++) out[i++] = g_mf_root[k];
    for (k = 0; rel[k]; k++) {
        if (i >= MF_PATH_MAX - 1) return 0;
        out[i++] = (mf_char)(rel[k] == '/' ? MF_SEP : (unsigned char)rel[k]);
    }
    out[i] = 0;
    return 1;
}

static int mf_exists(const char* rel) {
    mf_char p[MF_PATH_MAX];
    if (!mf_path(rel, p)) return 0;
#ifdef _WIN32
    return GetFileAttributesW(p) != 0xFFFFFFFFul;
#else
    {
        struct stat st;
        return stat(p, &st) == 0;
    }
#endif
}

/* Makes the folder `rel` (its parents must exist). Returns 1 when it is there. */
static int mf_mkdir(const char* rel) {
    mf_char p[MF_PATH_MAX];
    if (!mf_path(rel, p)) return 0;
#ifdef _WIN32
    CreateDirectoryW(p, 0);
#else
    mkdir(p, 0755);
#endif
    return mf_exists(rel);
}

static int mf_delete(const char* rel) {
    mf_char p[MF_PATH_MAX];
    if (!mf_path(rel, p)) return 0;
#ifdef _WIN32
    return DeleteFileW(p) != 0;
#else
    return unlink(p) == 0;
#endif
}

/* Removes the (empty) folder `rel`. Returns 1 on success. */
static int mf_rmdir(const char* rel) {
    mf_char p[MF_PATH_MAX];
    if (!mf_path(rel, p)) return 0;
#ifdef _WIN32
    return RemoveDirectoryW(p) != 0;
#else
    return rmdir(p) == 0;
#endif
}

/* Writes `size` bytes as the file `rel`, replacing it. Returns 1 on success. */
static int mf_write(const char* rel, const void* data, size_t size) {
    mf_char p[MF_PATH_MAX];
    if (!mf_path(rel, p)) return 0;
#ifdef _WIN32
    {
        /* GENERIC_WRITE, no sharing, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL */
        void* f = CreateFileW(p, 0x40000000ul, 0, 0, 2, 0x80, 0);
        unsigned long done = 0;
        int ok;
        if (f == (void*)(intptr_t)-1) return 0;
        ok = WriteFile(f, data, (unsigned long)size, &done, 0) && done == size;
        CloseHandle(f);
        return ok;
    }
#else
    {
        int f = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        const char* d = (const char*)data;
        size_t left = size;
        if (f < 0) return 0;
        while (left) {
            ssize_t w = write(f, d, left);
            if (w <= 0) break;
            d += w;
            left -= (size_t)w;
        }
        close(f);
        return left == 0;
    }
#endif
}

/* Copies the file `from` to `to` (replacing it). Returns 1 on success. */
static int mf_copy(const char* from, const char* to) {
    mf_char a[MF_PATH_MAX], b[MF_PATH_MAX];
    if (!mf_path(from, a) || !mf_path(to, b)) return 0;
#ifdef _WIN32
    return CopyFileW(a, b, 0) != 0;
#else
    {
        char buf[16384];
        int in = open(a, O_RDONLY), out, ok = 1;
        ssize_t r;
        if (in < 0) return 0;
        out = open(b, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (out < 0) {
            close(in);
            return 0;
        }
        while ((r = read(in, buf, sizeof buf)) > 0)
            if (write(out, buf, (size_t)r) != r) { ok = 0; break; }
        if (r < 0) ok = 0;
        close(in);
        close(out);
        return ok;
    }
#endif
}

/* Reads up to `max` bytes of the file `rel` into `out`. Returns how many, -1 when it can't be read. */
static int mf_read(const char* rel, void* out, size_t max) {
    mf_char p[MF_PATH_MAX];
    if (!mf_path(rel, p)) return -1;
#ifdef _WIN32
    {
        /* GENERIC_READ, FILE_SHARE_READ, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL */
        void* f = CreateFileW(p, 0x80000000ul, 1, 0, 3, 0x80, 0);
        unsigned long done = 0;
        int ok;
        if (f == (void*)(intptr_t)-1) return -1;
        ok = ReadFile(f, out, (unsigned long)max, &done, 0);
        CloseHandle(f);
        return ok ? (int)done : -1;
    }
#else
    {
        int f = open(p, O_RDONLY);
        ssize_t r, got = 0;
        if (f < 0) return -1;
        while ((size_t)got < max && (r = read(f, (char*)out + got, max - (size_t)got)) > 0) got += r;
        close(f);
        return (int)got;
    }
#endif
}

/* Puts `from` at `to` as a hard link (one copy on disk; NTFS, or any POSIX file system), else as a
 * copy. Returns 1 on success. */
static int mf_link(const char* from, const char* to) {
    mf_char a[MF_PATH_MAX], b[MF_PATH_MAX];
    if (!mf_path(from, a) || !mf_path(to, b)) return 0;
#ifdef _WIN32
    if (CreateHardLinkW(b, a, 0)) return 1;
#else
    if (link(a, b) == 0) return 1;
#endif
    return mf_copy(from, to);
}

/* 3.6.0: the installer (Import Looks: its code stays in assets/Import Looks), opened by the mod or by its launcher at the
 * top of the mod's folder, "Model Swap Framework Installer" (the user's name, with his eyes icon): Windows an .exe,
 * Linux and Steam Deck a .sh and a .desktop, macOS an .app. Android runs no Python: nothing there. */
#define MF_INSTALLER "Model Swap Framework Installer"
#define MF_TOOL_DIR "assets/Import Looks"
#define MF_LAUNCH_DIR "assets/Installer"

/* The OpenRAC folder running the game: the first folder above the game's program that holds its own Python (Windows
 * python\python.exe, elsewhere python/bin/python3), written to `rel` as UTF-8 for the launchers (3.6.0; until then in
 * the console's code page for the old batch file). Returns 1 when the file holds it. */
static mf_char g_mf_openrac[MF_PATH_MAX]; /* 3.4.0: the OpenRAC folder found, "" none */
static int mf_note_openrac(const char* rel) {
#ifdef _WIN32
    static const char tail[] = "python\\python.exe";
    mf_char p[MF_PATH_MAX];
    char line[MF_PATH_MAX * 3], old[MF_PATH_MAX * 3];
    int n = (int)GetModuleFileNameW(0, p, MF_PATH_MAX), k, len;
    unsigned long at;
    if (n <= 0 || n >= MF_PATH_MAX - 1) return 0;
    for (;;) {
        while (n > 0 && p[n - 1] != '\\' && p[n - 1] != '/') n--; /* to the parent, with its separator */
        if (n <= 0 || n + (int)sizeof tail > MF_PATH_MAX) return 0;
        for (k = 0; k < (int)sizeof tail; k++) p[n + k] = (mf_char)tail[k];
        at = GetFileAttributesW(p);
        if (at != 0xFFFFFFFFu && !(at & 0x10)) break; /* a file, not a folder */
        n--;
    }
    for (k = 0; k < n - 1 && k < MF_PATH_MAX - 1; k++) g_mf_openrac[k] = p[k];
    g_mf_openrac[k] = 0;
    len = WideCharToMultiByte(65001 /* CP_UTF8 */, 0, p, n - 1, line, (int)sizeof line - 2, 0, 0);
    if (len <= 0) return 0;
    line[len++] = '\r';
    line[len++] = '\n';
    if (mf_read(rel, old, sizeof old) == len) {
        for (k = 0; k < len && old[k] == line[k]; k++) {}
        if (k == len) return 1;
    }
    return mf_write(rel, line, (size_t)len);
#elif defined(__linux__) || defined(__APPLE__)
    static const char tail[] = "python/bin/python3";
    char p[MF_PATH_MAX], old[MF_PATH_MAX];
    struct stat st;
    long n, k;
#ifdef __APPLE__
    uint32_t size = sizeof p - 1;
    if (_NSGetExecutablePath(p, &size) != 0) return 0;
    n = (long)strlen(p);
#else
    n = (long)readlink("/proc/self/exe", p, sizeof p - 1);
#endif
    if (n <= 0) return 0;
    for (;;) {
        while (n > 0 && p[n - 1] != '/') n--;
        if (n <= 0 || n + (long)sizeof tail > MF_PATH_MAX) return 0;
        for (k = 0; k < (long)sizeof tail; k++) p[n + k] = tail[k];
        if (stat(p, &st) == 0 && S_ISREG(st.st_mode)) break;
        n--;
    }
    for (k = 0; k < n - 1 && k < MF_PATH_MAX - 1; k++) g_mf_openrac[k] = p[k];
    g_mf_openrac[k] = 0;
    p[n - 1] = '\n';
    if (mf_read(rel, old, sizeof old) == (int)n) {
        for (k = 0; k < n && old[k] == p[k]; k++) {}
        if (k == n) return 1;
    }
    return mf_write(rel, p, (size_t)n);
#else
    (void)rel;
    return 0;
#endif
}

#ifndef __ANDROID__
/* 1 when the files `a` and `b` of the mod's folder hold the same bytes (both readable, up to 256 KB). */
static int mf_same(const char* a, const char* b) {
    static char x[262144], y[262144];
    int n = mf_read(a, x, sizeof x), m, k;
    if (n < 0 || n >= (int)sizeof x) return 0;
    m = mf_read(b, y, sizeof y);
    if (m != n) return 0;
    for (k = 0; k < n && x[k] == y[k]; k++) {}
    return k == n;
}
/* `from` copied to `to` (both in the mod's folder) unless it is there already; executable on Linux and macOS. */
static int mf_place(const char* from, const char* to, int run) {
    if (!mf_exists(from)) return 0;
    if (!mf_same(from, to) && !mf_copy(from, to)) return 0;
#ifndef _WIN32
    if (run) {
        char b[MF_PATH_MAX];
        if (mf_path(to, b)) chmod(b, 0755);
    }
#else
    (void)run;
#endif
    return 1;
}
#endif

/* The installer's launchers at the top of the mod's folder (the user's: easy to find), from assets/Installer; written
 * when missing or changed, so an update brings its own. Returns 1 when they are there. */
static int mf_place_installer(void) {
#ifdef _WIN32
    return mf_place(MF_LAUNCH_DIR "/" MF_INSTALLER ".exe", MF_INSTALLER ".exe", 1);
#elif defined(__ANDROID__)
    return 0;
#elif defined(__linux__)
    /* the script, and a .desktop beside it (its name and the eyes in a file manager: Dolphin on the Steam Deck), which
     * needs full paths, so written here */
    static char text[MF_PATH_MAX * 3 + 512], esc[MF_PATH_MAX * 2];
    char root[MF_PATH_MAX];
    int n, k, e = 0;
    if (!mf_place(MF_LAUNCH_DIR "/" MF_INSTALLER ".sh", MF_INSTALLER ".sh", 1)) return 0;
    for (k = 0; k < g_mf_root_len && k < MF_PATH_MAX - 1; k++) root[k] = g_mf_root[k];
    root[k] = 0;
    for (k = 0; root[k] && e < (int)sizeof esc - 4; k++) { /* quoted, as the .desktop spec asks: \" \` \$ \\ , and %% */
        if (root[k] == '"' || root[k] == '`' || root[k] == '$' || root[k] == '\\') esc[e++] = '\\';
        if (root[k] == '%') esc[e++] = '%';
        esc[e++] = root[k];
    }
    esc[e] = 0;
    n = snprintf(text, sizeof text,
                 "[Desktop Entry]\nType=Application\nName=" MF_INSTALLER "\n"
                 "Comment=Brings looks from your other Ratchet & Clank games into Going Commando\n"
                 "Exec=/bin/bash \"%s" MF_INSTALLER ".sh\"\nIcon=%s" MF_LAUNCH_DIR "/slim_eyes.png\nTerminal=false\n"
                 "Categories=Game;\n", esc, root);
    if (n <= 0 || n >= (int)sizeof text) return 0;
    {
        char old[sizeof text];
        int m = mf_read(MF_INSTALLER ".desktop", old, sizeof old);
        if (m != n || memcmp(old, text, (size_t)n) != 0) mf_write(MF_INSTALLER ".desktop", text, (size_t)n);
    }
    {
        char b[MF_PATH_MAX];
        if (mf_path(MF_INSTALLER ".desktop", b)) chmod(b, 0755);
    }
    return 1;
#elif defined(__APPLE__)
    mf_mkdir(MF_INSTALLER ".app"), mf_mkdir(MF_INSTALLER ".app/Contents"), mf_mkdir(MF_INSTALLER ".app/Contents/MacOS");
    mf_mkdir(MF_INSTALLER ".app/Contents/Resources");
    return mf_place(MF_LAUNCH_DIR "/" MF_INSTALLER ".app/Contents/Info.plist", MF_INSTALLER ".app/Contents/Info.plist", 0) &&
           mf_place(MF_LAUNCH_DIR "/" MF_INSTALLER ".app/Contents/MacOS/installer", MF_INSTALLER ".app/Contents/MacOS/installer", 1) &&
           mf_place(MF_LAUNCH_DIR "/" MF_INSTALLER ".app/Contents/Resources/AppIcon.icns",
                    MF_INSTALLER ".app/Contents/Resources/AppIcon.icns", 0);
#else
    return 0;
#endif
}

#if !defined(_WIN32) && !defined(__ANDROID__) && (defined(__linux__) || defined(__APPLE__))
/* Runs `av` (a full path first) apart from the game: its own session, the output to nowhere, in `folder`; the game
 * doesn't wait for it and no process is left behind. Returns 1 when it started. */
static int mf_spawn(const char* folder, const char* const* av) {
    pid_t pid = fork();
    if (pid < 0) return 0;
    if (pid == 0) {
        if (fork() == 0) {
            int nul = open("/dev/null", O_RDWR);
            setsid();
            if (nul >= 0) dup2(nul, 0), dup2(nul, 1), dup2(nul, 2);
            if (folder && chdir(folder) != 0) _exit(127);
            execv(av[0], (char* const*)av);
            _exit(127);
        }
        _exit(0);
    }
    waitpid(pid, 0, 0);
    return 1;
}
#endif

#ifndef __ANDROID__
/* Opens the installer (with `args`, e.g. " --from-game"); the mod doesn't wait for it. With the OpenRAC folder known
 * (mf_note_openrac, this start) its own Python runs import_looks.py straight away: its pages open in the web browser,
 * no console or terminal. Else the launcher at the top of the mod's folder, which finds OpenRAC itself (and asks).
 * Returns 1 when it started. */
static int mf_open_installer(const char* args) {
#ifdef _WIN32
    static mf_char folder[MF_PATH_MAX], file[MF_PATH_MAX], command[MF_PATH_MAX * 3 + 64], exe[MF_PATH_MAX];
    mf_startup si;
    mf_process pi;
    int n = 0, k, e = 0;
    char* z = (char*)&si;
    for (k = 0; k < (int)sizeof si; k++) z[k] = 0;
    si.cb = sizeof si;
    if (g_mf_openrac[0] && mf_path(MF_TOOL_DIR "/import_looks.py", file) && mf_path(MF_TOOL_DIR, folder) &&
        GetFileAttributesW(file) != 0xFFFFFFFFu) { /* OpenRAC's pythonw (no console window) */
        static const char pyw[] = "\\python\\pythonw.exe";
        for (k = 0; g_mf_openrac[k] && e < MF_PATH_MAX - 32; k++) exe[e++] = g_mf_openrac[k];
        for (k = 0; pyw[k]; k++) exe[e++] = (mf_char)pyw[k];
        exe[e] = 0;
        if (GetFileAttributesW(exe) != 0xFFFFFFFFu) {
            command[n++] = '"';
            for (k = 0; exe[k]; k++) command[n++] = exe[k];
            for (k = 0; "\" -B \""[k]; k++) command[n++] = (mf_char)"\" -B \""[k];
            for (k = 0; file[k] && n < MF_PATH_MAX * 2; k++) command[n++] = file[k];
            for (k = 0; "\" --openrac \""[k]; k++) command[n++] = (mf_char)"\" --openrac \""[k];
            for (k = 0; g_mf_openrac[k] && n < MF_PATH_MAX * 3; k++) command[n++] = g_mf_openrac[k];
            command[n++] = '"';
            for (k = 0; args[k] && n < MF_PATH_MAX * 3 + 60; k++) command[n++] = (mf_char)args[k];
            command[n] = 0;
            if (CreateProcessW(exe, command, 0, 0, 0, 0x08000000 /* CREATE_NO_WINDOW */, 0, folder, &si, &pi)) {
                CloseHandle(pi.thread);
                CloseHandle(pi.process);
                return 1;
            }
            n = 0;
        }
    }
    /* the launcher (it finds OpenRAC, or asks) */
    if (!mf_path(MF_INSTALLER ".exe", exe) || !mf_path("", folder) || GetFileAttributesW(exe) == 0xFFFFFFFFu) return 0;
    command[n++] = '"';
    for (k = 0; exe[k] && n < MF_PATH_MAX; k++) command[n++] = exe[k];
    command[n++] = '"';
    for (k = 0; args[k] && n < MF_PATH_MAX + 60; k++) command[n++] = (mf_char)args[k];
    command[n] = 0;
    if (!CreateProcessW(exe, command, 0, 0, 0, 0, 0, folder, &si, &pi)) return 0;
    CloseHandle(pi.thread);
    CloseHandle(pi.process);
    return 1;
#elif defined(__linux__) || defined(__APPLE__)
    static char py[MF_PATH_MAX + 32], tool[MF_PATH_MAX], root[MF_PATH_MAX], arg[64];
    const char* home = getenv("HOME");
    const char* av[8];
    struct stat st;
    int a = 0, k;
#ifdef __linux__
    /* The AppImage launcher's variables pointing into its mount are taken out first, so what runs starts as it would
     * from the desktop. */
    static const char* const ONE[] = {"PYTHONHOME", "GTK_DATA_PREFIX", "GTK_EXE_PREFIX", "GTK_IM_MODULE_FILE",
                                      "GDK_PIXBUF_MODULE_FILE", "GIO_MODULE_DIR"};
    static const char* const LIST[] = {"PATH", "LD_LIBRARY_PATH", "QT_PLUGIN_PATH", "PYTHONPATH", "PERLLIB",
                                       "GST_PLUGIN_SYSTEM_PATH", "GST_PLUGIN_SYSTEM_PATH_1_0", "GTK_PATH",
                                       "GI_TYPELIB_PATH", "GSETTINGS_SCHEMA_DIR", "XDG_DATA_DIRS"};
    static char kept[8192];
    const char* appdir = getenv("APPDIR");
    size_t ad = appdir ? strlen(appdir) : 0;
    unsigned v;
    if (ad) {
        for (v = 0; v < sizeof ONE / sizeof *ONE; v++) {
            const char* x = getenv(ONE[v]);
            if (x && strncmp(x, appdir, ad) == 0) unsetenv(ONE[v]);
        }
        for (v = 0; v < sizeof LIST / sizeof *LIST; v++) {
            const char *x = getenv(LIST[v]), *e;
            size_t o = 0, len;
            if (!x) continue;
            for (; *x; x = *e ? e + 1 : e) {
                for (e = x; *e && *e != ':'; e++) {}
                len = (size_t)(e - x);
                if ((len >= ad && strncmp(x, appdir, ad) == 0) || o + len + 2 > sizeof kept) continue;
                if (o) kept[o++] = ':';
                memcpy(kept + o, x, len), o += len;
            }
            kept[o] = 0;
            if (o) setenv(LIST[v], kept, 1);
            else unsetenv(LIST[v]);
        }
    }
#endif
    for (k = 0; args[k] == ' '; k++) {}
    snprintf(arg, sizeof arg, "%s", args + k);
    if (g_mf_openrac[0] && mf_path(MF_TOOL_DIR "/import_looks.py", tool) && stat(tool, &st) == 0 &&
        snprintf(py, sizeof py, "%s/python/bin/python3", g_mf_openrac) < (int)sizeof py && access(py, X_OK) == 0) {
        av[a++] = py, av[a++] = "-B", av[a++] = tool, av[a++] = "--openrac", av[a++] = g_mf_openrac;
        if (arg[0]) av[a++] = arg;
        av[a] = 0;
        return mf_spawn(home, av);
    }
#ifdef __APPLE__
    if (!mf_path(MF_INSTALLER ".app", root) || stat(root, &st) != 0) return 0;
    av[a++] = "/usr/bin/open", av[a++] = root, av[a] = 0;
    return mf_spawn(home, av);
#else
    /* the script in a terminal (it asks where OpenRAC is) */
    {
        static const char* const TERMS[][2] = {{"konsole", "-e"}, {"gnome-terminal", "--"}, {"kgx", "--"},
                                               {"xfce4-terminal", "-x"}, {"mate-terminal", "-x"}, {"alacritty", "-e"},
                                               {"kitty", 0}, {"xterm", "-e"}, {"x-terminal-emulator", "-e"}};
        static char term[MF_PATH_MAX], script[MF_PATH_MAX];
        const char* path = getenv("PATH");
        unsigned t;
        if (!mf_path(MF_INSTALLER ".sh", script) || stat(script, &st) != 0 || !mf_path("", root)) return 0;
        if (!path || !*path) path = "/usr/local/bin:/usr/bin:/bin";
        for (t = 0; t < sizeof TERMS / sizeof *TERMS; t++) {
            const char *x = path, *e;
            for (; *x; x = *e ? e + 1 : e) {
                int n;
                for (e = x; *e && *e != ':'; e++) {}
                n = snprintf(term, sizeof term, "%.*s/%s", (int)(e - x), x, TERMS[t][0]);
                if (n > 0 && n < (int)sizeof term && access(term, X_OK) == 0) {
                    av[a++] = term;
                    if (TERMS[t][1]) av[a++] = TERMS[t][1];
                    av[a++] = "/bin/bash", av[a++] = script;
                    if (arg[0]) av[a++] = arg;
                    av[a] = 0;
                    return mf_spawn(root, av);
                }
            }
        }
        return 0;
    }
#endif
#else
    (void)args;
    return 0;
#endif
}
#endif

#endif
