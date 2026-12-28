// Small helpers: memory, text, files and Windows. All text is UTF-8 with a 0 at the end, Windows gets UTF-16.
#pragma once
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS // call COM functions like ISpVoice_Speak(...)
#define _CRT_SECURE_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <wincodec.h>
#include <sapi.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "user32")
#pragma comment(lib, "gdi32")
#pragma comment(lib, "advapi32")
#pragma comment(lib, "ws2_32")
#pragma comment(lib, "winmm")
#pragma comment(lib, "dwmapi")
#pragma comment(lib, "uxtheme")
#pragma comment(lib, "ole32")
#pragma comment(lib, "sapi")
#pragma comment(lib, "windowscodecs")
// modern look of message boxes and lists
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' " \
    "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

constexpr int PATH_SIZE = 2048;
constexpr int NAME_SIZE = 800; // a file name of Windows is never longer

/// Folder of all files that the user or the app changes: %APPDATA%\Dota2Reminder. So the exe works in any folder.
static char root[PATH_SIZE];

// -------------------------------------------------------------------- memory

/// Without memory the app can not go on.
static void *checked(void *memory) {
    if (!memory) ExitProcess(3);
    return memory;
}

/// Memory full of zeros. Give it back with `free`.
static void *make(size_t size) { return checked(calloc(1, size ? size : 1)); }

static void *grow(void *items, int *room, int count, size_t size) {
    if (count < *room) return items;
    *room = *room ? *room * 2 : 8;
    return checked(realloc(items, *room * size));
}

// Every list is a struct with `items`, `count` and `room`. An empty one is full of zeros.
#define push(list, ...) \
    ((list)->items = grow((list)->items, &(list)->room, (list)->count, sizeof *(list)->items), \
     (list)->items[(list)->count++] = (__VA_ARGS__))
#define drop(list) (free((list)->items), (list)->items = NULL, (list)->count = (list)->room = 0)
#define count_of(array) ((int)(sizeof(array) / sizeof *(array)))

// -------------------------------------------------------------------- text

/// Copy a text in an array. It is cut if it does not fit.
#define set_text(array, text) ((void)snprintf(array, sizeof(array), "%s", text))

static char *copy_text(const char *text) { return checked(_strdup(text)); }

static bool same(const char *a, const char *b) { return strcmp(a, b) == 0; }

static bool starts_with(const char *text, const char *start) { return strncmp(text, start, strlen(start)) == 0; }

static bool ends_with(const char *text, const char *end) {
    size_t size = strlen(text), wanted = strlen(end);
    return size >= wanted && same(text + size - wanted, end);
}

static bool is_space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

/// Cut spaces at both ends. It changes the text and returns its new start.
static char *trim(char *text) {
    while (is_space(*text)) text++;
    size_t size = strlen(text);
    while (size > 0 && is_space(text[size - 1])) size--;
    text[size] = 0;
    return text;
}

static void replace_letter(char *text, char old, char new) {
    for (; *text; text++) if (*text == old) *text = new;
}

/// Only A to Z, other letters stay.
static void lower(char *text) {
    for (; *text; text++) if (*text >= 'A' && *text <= 'Z') *text += 'a' - 'A';
}

static int count_letter(const char *text, char letter) {
    int count = 0;
    for (; *text; text++) count += *text == letter;
    return count;
}

/// Letters in this text, also the ones with more than one byte.
static int letters(const char *text, size_t size) {
    int count = 0;
    for (size_t i = 0; i < size; i++) count += (text[i] & 0xc0) != 0x80;
    return count;
}

/// A text that grows. Give it back with `free(text.data)`.
typedef struct { char *data; size_t size, room; } Text;

static void add_part(Text *text, const char *part, size_t size) {
    if (text->size + size + 1 > text->room) {
        text->room = (text->size + size + 1) * 2;
        text->data = checked(realloc(text->data, text->room));
    }
    memcpy(text->data + text->size, part, size);
    text->size += size;
    text->data[text->size] = 0;
}

static void add_text(Text *text, const char *part) { add_part(text, part, strlen(part)); }

/// Add spaces until it has this many letters.
static void add_padded(Text *text, const char *part, int width) {
    add_text(text, part);
    for (int i = letters(part, strlen(part)); i < width; i++) add_text(text, " ");
}

/// A list of texts. It owns them.
typedef struct { char **items; int count, room; } Lines;

static void lines_add(Lines *lines, const char *text) { push(lines, copy_text(text)); }

/// Takes over `line`.
static void lines_insert(Lines *lines, int place, char *line) {
    push(lines, NULL);
    if (place >= lines->count) place = lines->count - 1;
    memmove(&lines->items[place + 1], &lines->items[place], (lines->count - 1 - place) * sizeof(char *));
    lines->items[place] = line;
}

/// Take a line out of the list. The caller owns it then.
static char *lines_take(Lines *lines, int place) {
    char *line = lines->items[place];
    lines->count--;
    memmove(&lines->items[place], &lines->items[place + 1], (lines->count - place) * sizeof(char *));
    return line;
}

static void lines_free(Lines *lines) {
    for (int i = 0; i < lines->count; i++) free(lines->items[i]);
    drop(lines);
}

static Lines lines_copy(const Lines *lines) {
    Lines copy = {};
    for (int i = 0; i < lines->count; i++) lines_add(&copy, lines->items[i]);
    return copy;
}

static bool lines_same(const Lines *a, const Lines *b) {
    if (a->count != b->count) return false;
    for (int i = 0; i < a->count; i++) if (!same(a->items[i], b->items[i])) return false;
    return true;
}

/// Place of a text in the list, or -1.
static int lines_find(const Lines *lines, const char *text) {
    for (int i = 0; i < lines->count; i++) if (same(lines->items[i], text)) return i;
    return -1;
}

/// The lines of a text, without their ends.
static Lines lines_split(const char *text) {
    Lines lines = {};
    while (*text) {
        size_t size = strcspn(text, "\n");
        size_t end = size > 0 && text[size] && text[size - 1] == '\r' ? size - 1 : size;
        char *line = make(end + 1);
        memcpy(line, text, end);
        push(&lines, line);
        text += size + (text[size] == '\n');
    }
    return lines;
}

/// Every line gets this end. Give it back with `free`.
static char *lines_join(const Lines *lines, const char *end) {
    Text text = {};
    add_text(&text, "");
    for (int i = 0; i < lines->count; i++) {
        add_text(&text, lines->items[i]);
        add_text(&text, end);
    }
    return text.data;
}

/// Text for Windows. Give it back with `free`.
static wchar_t *wide(const char *text) {
    int size = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *out = make(size * sizeof(wchar_t));
    MultiByteToWideChar(CP_UTF8, 0, text, -1, out, size);
    return out;
}

/// Text from Windows. Give it back with `free`.
static char *narrow(const wchar_t *text) {
    int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    char *out = make(size);
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out, size, NULL, NULL);
    return out;
}

// -------------------------------------------------------------------- console and errors

static bool quiet; // for tests

/// Write to the console, or to a file if the output goes there. Shows only if the app was started in a console.
static void print(const char *format, ...) {
    if (quiet) return;
    va_list values;
    va_start(values, format);
    int size = _vscprintf(format, values);
    va_end(values);
    if (size < 0) return;
    char *text = make(size + 1);
    va_start(values, format);
    vsnprintf(text, size + 1, format, values);
    va_end(values);

    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode, written;
    if (GetConsoleMode(out, &mode)) {
        wchar_t *words = wide(text);
        WriteConsoleW(out, words, (DWORD)wcslen(words), &written, NULL);
        free(words);
    } else if (out && out != INVALID_HANDLE_VALUE) {
        WriteFile(out, text, size, &written, NULL);
    }
    free(text);
}

/// Why the last function of Windows did not work. Every thread has its own text.
static const char *last_error(void) {
    static _Thread_local char out[600];
    DWORD code = GetLastError();
    wchar_t words[200] = L"";
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code, 0, words, 200, NULL);
    char *text = narrow(words);
    if (*trim(text)) set_text(out, trim(text));
    else snprintf(out, sizeof out, "error %lu", code);
    free(text);
    return out;
}

static int show_box(HWND window, const char *text, const char *title, UINT style) {
    wchar_t *words = wide(text), *title_words = wide(title);
    int answer = MessageBoxW(window, words, title_words, style);
    free(words);
    free(title_words);
    return answer;
}

static void show_error(const char *text) { show_box(NULL, text, "Dota 2 reminders", MB_ICONERROR); }

/// Seconds of the PC.
static double now(void) {
    LARGE_INTEGER ticks, per_second;
    QueryPerformanceCounter(&ticks);
    QueryPerformanceFrequency(&per_second);
    return (double)ticks.QuadPart / (double)per_second.QuadPart;
}

/// Start a thread that nobody waits for.
static bool start_thread(LPTHREAD_START_ROUTINE entry, void *data) {
    HANDLE thread = CreateThread(NULL, 0, entry, data, 0, NULL);
    if (!thread) return false;
    CloseHandle(thread);
    return true;
}

/// A variable of the system, empty if it does not exist.
static void read_variable(const wchar_t *name, char *out, size_t size) {
    wchar_t words[PATH_SIZE] = L"";
    if (GetEnvironmentVariableW(name, words, PATH_SIZE) >= PATH_SIZE) words[0] = 0;
    char *text = narrow(words);
    snprintf(out, size, "%s", text);
    free(text);
}

/// Full path of the exe, with \.
static void exe_path(char *out, size_t size) {
    wchar_t words[PATH_SIZE] = L"";
    GetModuleFileNameW(NULL, words, PATH_SIZE);
    char *text = narrow(words);
    snprintf(out, size, "%s", text);
    free(text);
}

// -------------------------------------------------------------------- files

/// Time of the last change. -1 = no such file.
static long long changed(const char *path) {
    wchar_t *words = wide(path);
    WIN32_FILE_ATTRIBUTE_DATA data;
    bool good = GetFileAttributesExW(words, GetFileExInfoStandard, &data);
    free(words);
    if (!good || data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return -1;
    return (long long)data.ftLastWriteTime.dwHighDateTime << 32 | data.ftLastWriteTime.dwLowDateTime;
}

static bool is_folder(const char *path) {
    wchar_t *words = wide(path);
    DWORD kind = GetFileAttributesW(words);
    free(words);
    return kind != INVALID_FILE_ATTRIBUTES && kind & FILE_ATTRIBUTE_DIRECTORY;
}

/// Whole file as text. NULL = can not read it, see `last_error`. Give it back with `free`.
static char *read_file(const char *path) {
    wchar_t *words = wide(path);
    HANDLE file = CreateFileW(words, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
        OPEN_EXISTING, 0, NULL);
    free(words);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER size;
    char *text = NULL;
    DWORD got = 0;
    if (GetFileSizeEx(file, &size) && size.QuadPart < 1 << 30) {
        text = make((size_t)size.QuadPart + 1);
        if (!ReadFile(file, text, (DWORD)size.QuadPart, &got, NULL)) {
            DWORD error = GetLastError();
            free(text);
            text = NULL;
            SetLastError(error);
        }
    }
    DWORD error = GetLastError();
    CloseHandle(file);
    SetLastError(error);
    // a 0 would end the text too early
    if (text) for (DWORD i = 0; i < got; i++) if (!text[i]) text[i] = ' ';
    return text;
}

static bool write_file(const char *path, const char *text) {
    wchar_t *words = wide(path);
    HANDLE file = CreateFileW(words, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, 0, NULL);
    free(words);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD size = (DWORD)strlen(text), written = 0;
    bool good = WriteFile(file, text, size, &written, NULL) && written == size;
    DWORD error = GetLastError();
    CloseHandle(file);
    SetLastError(error);
    return good;
}

/// Write a new file, then swap. So the app never reads half a file.
static bool replace_file(const char *path, const char *text) {
    char temp[PATH_SIZE + 4];
    snprintf(temp, sizeof temp, "%s.tmp", path);
    if (!write_file(temp, text)) return false;
    wchar_t *from = wide(temp), *to = wide(path);
    bool good = MoveFileExW(from, to, MOVEFILE_REPLACE_EXISTING);
    free(from);
    free(to);
    return good;
}

/// Make a folder, and the ones above it. The path has /.
static bool make_folder(const char *path) {
    char part[PATH_SIZE];
    set_text(part, path);
    for (char *at = part + 1; ; at++) {
        if (*at && *at != '/') continue;
        char old = *at;
        *at = 0;
        wchar_t *words = wide(part);
        CreateDirectoryW(words, NULL); // it can exist already
        free(words);
        *at = old;
        if (!old) return is_folder(path);
    }
}

static int compare_names(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/// Names of everything in a folder, in the order of their letters. Empty if there is no such folder.
static Lines list_folder(const char *path) {
    Lines names = {};
    char pattern[PATH_SIZE + 2];
    snprintf(pattern, sizeof pattern, "%s/*", path);
    wchar_t *words = wide(pattern);
    WIN32_FIND_DATAW found;
    HANDLE search = FindFirstFileW(words, &found);
    free(words);
    if (search == INVALID_HANDLE_VALUE) return names;
    do {
        char *name = narrow(found.cFileName);
        if (same(name, ".") || same(name, "..")) free(name);
        else push(&names, name);
    } while (FindNextFileW(search, &found));
    FindClose(search);
    if (names.count) qsort(names.items, names.count, sizeof(char *), compare_names);
    return names;
}

/// Name of the file without folder. The path has /.
static const char *file_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}
