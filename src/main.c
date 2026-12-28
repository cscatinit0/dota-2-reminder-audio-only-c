// Dota 2 audio reminder. See CLAUDE.md. The compiler gets only this file, every .c file includes the ones it needs.
#include "gui.c"
#include "prepare.c"
#include "setup.c"

/// Returns the exit code.
static int fail(const char *text) {
    show_error(text);
    return 1;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int) {
    AttachConsole(ATTACH_PARENT_PROCESS); // of the program that started this one
    if (wcsstr(arguments, L"--setup")) {
        run_setup(); // it needs no files
        return 0;
    }
    char data[PATH_SIZE - 20], exe_folder[PATH_SIZE], text[PATH_SIZE + 700];
    read_variable(L"APPDATA", data, sizeof data);
    snprintf(root, sizeof root, "%s/Dota2Reminder", *data ? data : ".");
    replace_letter(root, '\\', '/');
    exe_path(exe_folder, sizeof exe_folder);
    replace_letter(exe_folder, '\\', '/');
    *strrchr(exe_folder, '/') = 0;
    if (!prepare(exe_folder)) {
        snprintf(text, sizeof text, "Can not make the folder %s\n\n%s", root, last_error());
        return fail(text);
    }
    CO_MTA_USAGE_COOKIE cookie;
    CoIncrementMTAUsage(&cookie); // now all threads can use COM: speech and pictures
    snprintf(text, sizeof text, "%s/TTS_options.txt", root);
    bool only_voices = wcsstr(arguments, L"--voices");
    if (only_voices || changed(text) == -1) {
        bool good = update_voices();
        if (only_voices) return good ? 0 : 1;
    }
    SOCKET listener = open_port();
    if (listener == INVALID_SOCKET) return fail("Already running, or port is used by another program.");
    SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); // Dota goes first
    start_state();
    if (!start_thread(server_thread, (void *)listener) || !start_thread(clock_thread, NULL)) {
        return fail("Can not start the app.");
    }
    print("Sound test: you should hear 1 beep\n");
    beep();
    print("Waiting for match...\n");
    run_window();
    // Not ExitProcess: it hangs while a text is spoken. All files are written already
    TerminateProcess(GetCurrentProcess(), 0);
    return 0;
}
