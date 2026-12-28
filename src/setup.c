// Dota config, launch option check and autostart. Run setup.bat. Safe to run again.
#pragma once
#include "assets.c"
#include "win.c"

#define CONFIG "gamestate_integration_runes.cfg"
#define OPTION "-gamestateintegration"
static const wchar_t RUN[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run"; // programs that start with Windows
static const wchar_t RUN_NAME[] = L"Dota2Reminder";

static bool find_steam(char *steam, size_t size) {
    wchar_t words[1024] = L"";
    DWORD bytes = sizeof words;
    LSTATUS result = RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, NULL,
        words, &bytes);
    if (result != ERROR_SUCCESS || !words[0]) return false;
    char *text = narrow(words);
    replace_letter(text, '\\', '/');
    snprintf(steam, size, "%s", text);
    free(text);
    return true;
}

/// All Steam library folders of libraryfolders.vdf: lines like "path"  "D:\\Steam"
static Lines read_libraries(const char *text) {
    Lines libraries = {}, lines = lines_split(text);
    for (int i = 0; i < lines.count; i++) {
        char *line = trim(lines.items[i]);
        if (!starts_with(line, "\"path\"")) continue;
        char *path = trim(line + 6), *to = path;
        for (const char *from = path; *from; from++) {
            if (*from == '"') continue;
            if (from[0] == '\\' && from[1] == '\\') from++;
            *to++ = *from == '\\' ? '/' : *from;
        }
        *to = 0;
        lines_add(&libraries, path);
    }
    lines_free(&lines);
    return libraries;
}

/// The cfg folder of Dota.
static bool find_dota(const char *steam, char *cfg, size_t size) {
    char path[PATH_SIZE];
    snprintf(path, sizeof path, "%s/steamapps/libraryfolders.vdf", steam);
    char *text = read_file(path);
    Lines libraries = read_libraries(text ? text : "");
    free(text);
    lines_insert(&libraries, 0, copy_text(steam));
    bool found = false;
    for (int i = 0; i < libraries.count && !found; i++) {
        snprintf(cfg, size, "%s/steamapps/common/dota 2 beta/game/dota/cfg", libraries.items[i]);
        found = is_folder(cfg);
    }
    lines_free(&libraries);
    return found;
}

/// Only reads Steam settings, never changes them.
static bool has_launch_option(const char *steam) {
    char path[PATH_SIZE];
    snprintf(path, sizeof path, "%s/userdata", steam);
    Lines users = list_folder(path);
    bool found = false;
    for (int i = 0; i < users.count && !found; i++) {
        snprintf(path, sizeof path, "%s/userdata/%s/config/localconfig.vdf", steam, users.items[i]);
        char *text = read_file(path);
        found = text && strstr(text, OPTION);
        free(text);
    }
    lines_free(&users);
    return found;
}

/// Write the config in the cfg folder of Dota. `path` gets its place.
static bool install_config(const char *cfg, char *path, size_t size) {
    snprintf(path, size, "%s/gamestate_integration", cfg);
    if (!make_folder(path)) return false;
    snprintf(path, size, "%s/gamestate_integration/" CONFIG, cfg);
    return write_file(path, DOTA_CONFIG);
}

static void set_autostart(void) {
    // older versions of the app used files in the Startup folder
    static const wchar_t *const OLD[] = {L"rune-reminder.pyw", L"rune-reminder.bat"};
    for (int i = 0; i < count_of(OLD); i++) {
        wchar_t path[PATH_SIZE], full[PATH_SIZE];
        _snwprintf_s(path, PATH_SIZE, _TRUNCATE,
            L"%%APPDATA%%\\Microsoft\\Windows\\Start Menu\\Programs\\Startup\\%ls", OLD[i]);
        DWORD size = ExpandEnvironmentStringsW(path, full, PATH_SIZE);
        if (size > 0 && size <= PATH_SIZE) DeleteFileW(full);
    }
    print("Start with Windows? y/N (Enter = no): ");
    char answer[100] = "";
    DWORD size = 0;
    ReadFile(GetStdHandle(STD_INPUT_HANDLE), answer, sizeof answer - 1, &size, NULL);
    if (_stricmp(trim(answer), "y") == 0) {
        wchar_t path[PATH_SIZE], command[PATH_SIZE + 2];
        GetModuleFileNameW(NULL, path, PATH_SIZE);
        int count = _snwprintf_s(command, count_of(command), _TRUNCATE, L"\"%ls\"", path);
        LSTATUS result = RegSetKeyValueW(HKEY_CURRENT_USER, RUN, RUN_NAME, REG_SZ, command,
            (count + 1) * sizeof(wchar_t));
        print(result == ERROR_SUCCESS ? "OK    autostart is ON\n" : "ERROR can not turn autostart on\n");
    } else {
        RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, RUN_NAME); // an error only means that it was off
        print("OK    autostart is OFF\n");
    }
}

static void run_setup(void) {
    char steam[PATH_SIZE], cfg[PATH_SIZE], path[PATH_SIZE];
    bool has_steam = find_steam(steam, sizeof steam);
    if (has_steam && find_dota(steam, cfg, sizeof cfg)) {
        if (install_config(cfg, path, sizeof path)) {
            replace_letter(path, '/', '\\');
            print("OK    Dota config: %s\n", path);
        } else {
            print("ERROR can not write " CONFIG ": %s\n", last_error());
        }
    } else {
        print("ERROR Dota 2 not found. Copy " CONFIG " of the project by hand to:\n");
        print("      dota 2 beta\\game\\dota\\cfg\\gamestate_integration\n");
    }
    if (has_steam && has_launch_option(steam)) {
        print("OK    launch option " OPTION "\n");
    } else {
        print("TODO  Steam > Dota 2 > Properties > Launch Options, add: " OPTION "\n");
    }
    set_autostart();
    print("Done. Restart Dota, then run Dota2Reminder.exe\n");
}
