// Local server that gets data from Dota, and the thread that counts the seconds.
#pragma once
#include "sound.c"

constexpr int PORT = 44444;
constexpr int MAX_BODY = 1 << 20; // Dota sends less than 1 KB

/// Plays the rules while Dota sends nothing. Never returns.
static DWORD WINAPI clock_thread(void *) {
    while (true) {
        lock();
        double next = next_second(&state.engine, now());
        bool in_match = state.engine.in_match;
        unlock();
        // paused: look every 5 seconds, no match: sleep
        WaitForSingleObject(news, next >= 0.0 ? (DWORD)(next * 1000.0) + 1 : in_match ? 5000 : INFINITE);
        lock();
        Plays plays = count_seconds(&state.engine, now());
        unlock();
        play_all(plays);
    }
}

/// Size of the body. `head` is the text before it.
static int body_size(const char *head) {
    Lines lines = lines_split(head);
    long long size = 0;
    for (int i = 0; i < lines.count; i++) {
        if (_strnicmp(lines.items[i], "content-length:", 15) != 0) continue;
        if (!read_number(trim(lines.items[i] + 15), &size)) size = 0;
        break;
    }
    lines_free(&lines);
    return (int)min(size, MAX_BODY + 1);
}

/// Read one POST of Dota. Answer first, then do the work. NULL = error. Give the body back with `free`.
static char *read_request(SOCKET client) {
    static const char ANSWER[] = "HTTP/1.0 200 OK\r\n\r\n";
    Text all = {};
    char part[16384];
    size_t start = 0, wanted = 0; // of the body, and bytes with the headers. 0 = not known yet
    while (!wanted || all.size < wanted) {
        int size = recv(client, part, sizeof part, 0);
        if (size <= 0 || all.size > 2 * MAX_BODY) goto bad;
        for (int i = 0; i < size; i++) if (!part[i]) part[i] = ' '; // a 0 would end the text
        add_part(&all, part, size);
        const char *head_end = wanted ? NULL : strstr(all.data, "\r\n\r\n");
        if (!head_end) continue;
        start = head_end + 4 - all.data;
        char *head = make(start + 1);
        memcpy(head, all.data, start);
        int body = body_size(head);
        free(head);
        if (body > MAX_BODY) goto bad;
        wanted = start + body;
    }
    if (send(client, ANSWER, sizeof ANSWER - 1, 0) < 0) goto bad;
    memmove(all.data, all.data + start, all.size - start + 1);
    return all.data;
bad:
    free(all.data);
    return NULL;
}

/// Sleeps until Dota sends data. Never returns.
static DWORD WINAPI server_thread(void *data) {
    SOCKET listener = (SOCKET)data;
    while (true) {
        SOCKET client = accept(listener, NULL, NULL);
        if (client == INVALID_SOCKET) {
            Sleep(100);
            continue;
        }
        // a broken program can not block Dota
        DWORD wait = 5000;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char *)&wait, sizeof wait);
        setsockopt(client, SOL_SOCKET, SO_SNDTIMEO, (const char *)&wait, sizeof wait);
        char *body = read_request(client);
        closesocket(client);
        GameData game;
        bool good = body && read_game_data(body, &game);
        free(body);
        if (!good) continue;
        lock();
        Plays plays = use_game_data(&state.engine, &game, now());
        unlock();
        play_all(plays);
        SetEvent(news);
    }
}

/// Listen to Dota. INVALID_SOCKET = the port is used.
static SOCKET open_port(void) {
    // another port is only for tests, Dota uses the one of the .cfg
    char text[20];
    long long port = PORT;
    read_variable(L"REMINDER_PORT", text, sizeof text);
    if (!read_number(text, &port)) port = PORT;
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    struct sockaddr_in address = {.sin_family = AF_INET, .sin_port = htons((u_short)port)};
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(listener, (struct sockaddr *)&address, sizeof address) != 0 || listen(listener, 128) != 0) {
        return INVALID_SOCKET;
    }
    return listener;
}
