// Makes the folder of the user at the first start.
#pragma once
#include "assets.c"
#include "win.c"

/// Copy a file, never replace a newer one. No such file is fine too.
static bool copy_new(const char *from_folder, const char *to_folder, const char *name) {
    char from[PATH_SIZE], to[PATH_SIZE];
    snprintf(from, sizeof from, "%s/%s", from_folder, name);
    snprintf(to, sizeof to, "%s/%s", to_folder, name);
    if (changed(from) == -1) return true;
    wchar_t *source = wide(from), *target = wide(to);
    bool good = CopyFileW(source, target, TRUE) || GetLastError() == ERROR_FILE_EXISTS;
    free(source);
    free(target);
    return good;
}

/// Older versions had their files next to the exe: copy them. Return false after an error, see `last_error`.
static bool prepare(const char *exe_folder) {
    char reminders[PATH_SIZE], old[PATH_SIZE], path[PATH_SIZE];
    snprintf(reminders, sizeof reminders, "%s/reminders", root);
    if (!is_folder(reminders)) {
        if (!make_folder(reminders)) return false;
        snprintf(old, sizeof old, "%s/reminders", exe_folder);
        Lines files = list_folder(old);
        bool good = true;
        for (int i = 0; i < files.count && good; i++) {
            if (ends_with(files.items[i], ".txt")) good = copy_new(old, reminders, files.items[i]);
        }
        lines_free(&files);
        static const char *const NAMES[] = {"TTS_options.txt", "last_hero.txt", "volume.txt"};
        for (int i = 0; i < count_of(NAMES) && good; i++) good = copy_new(exe_folder, root, NAMES[i]);
        if (!good) return false;
    }
    snprintf(path, sizeof path, "%s/default.txt", reminders);
    return changed(path) != -1 || write_file(path, DEFAULT_REMINDERS);
}
