// Reads the few values that the app needs from the JSON of Dota.
#pragma once
#include "win.c"

static const char *json_space(const char *at) { return at + strspn(at, " \t\r\n"); }

/// End of the string that starts here, or NULL.
static const char *json_string(const char *at) {
    if (*at++ != '"') return NULL;
    for (; *at != '"'; at++) {
        if (*at == '\\') at++;
        if ((unsigned char)*at < ' ') return NULL;
    }
    return at + 1;
}

/// End of the value that starts here. NULL = this is not JSON.
static const char *json_skip(const char *at, int depth) {
    at = json_space(at);
    if (*at == '"') return json_string(at);
    if (*at == '{' || *at == '[') {
        bool object = *at == '{';
        char close = object ? '}' : ']';
        if (depth > 50) return NULL;
        at = json_space(at + 1);
        if (*at == close) return at + 1;
        while (true) {
            if (object) {
                at = json_string(json_space(at));
                if (!at) return NULL;
                at = json_space(at);
                if (*at++ != ':') return NULL;
            }
            at = json_skip(at, depth + 1);
            if (!at) return NULL;
            at = json_space(at);
            if (*at == close) return at + 1;
            if (*at++ != ',') return NULL;
        }
    }
    static const char *const WORDS[] = {"true", "false", "null"};
    for (int i = 0; i < count_of(WORDS); i++) if (starts_with(at, WORDS[i])) return at + strlen(WORDS[i]);
    size_t size = strspn(at, "0123456789+-.eE");
    return size > 0 ? at + size : NULL;
}

/// Value of a field, or NULL. The object must be good JSON.
static const char *json_field(const char *object, const char *name) {
    if (*object != '{') return NULL;
    const char *at = json_space(object + 1);
    while (*at == '"') {
        const char *end = json_string(at);
        bool found = (size_t)(end - at - 2) == strlen(name) && strncmp(at + 1, name, strlen(name)) == 0;
        const char *value = json_space(json_space(end) + 1); // after the :
        if (found) return value;
        at = json_space(json_skip(value, 0));
        if (*at == ',') at = json_space(at + 1);
    }
    return NULL;
}

/// Text or number as text. Empty if there is no such field.
static void json_text(const char *object, const char *name, char *out, size_t size) {
    const char *value = json_field(object, name);
    *out = 0;
    if (!value || !strchr("\"-0123456789", *value)) return;
    const char *end = json_skip(value, 0);
    if (*value == '"') value++, end--;
    snprintf(out, size, "%.*s", (int)(end - value), value);
}

/// 1 = true, 0 = false, -1 = no such field.
static int json_bool(const char *object, const char *name) {
    const char *value = json_field(object, name);
    if (!value) return -1;
    return starts_with(value, "true") ? 1 : starts_with(value, "false") ? 0 : -1;
}
