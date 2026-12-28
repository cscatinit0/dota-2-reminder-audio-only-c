// Reads the lines of a reminder file.
#pragma once
#include "win.c"

constexpr long long NEVER = LLONG_MAX; // value of `end` if the reminder never ends
constexpr int RULE_TEXT = 1000; // bytes. A row with a longer text is a bad line
constexpr int VOICE_NAME = 200;

enum { TEXT_CELL, START, END, INTERVAL, SPEED, COUNT, TTS, CELLS };
/// Column names in the order of the file.
static const char *const COLUMNS[CELLS] = {"reminder", "start", "end", "interval", "reading speed", "count", "TTS"};

typedef enum { SPEECH, BEEP, PING } Sound;

/// One line of TTS_options.txt.
typedef struct { long long id; char name[VOICE_NAME]; } Voice;
typedef struct { Voice *items; int count, room; } Voices;

/// One reminder line.
typedef struct {
    Sound sound; // SPEECH = speak the text
    char text[RULE_TEXT];
    long long start;
    long long end;
    long long interval; // 0 = once
    double speed;
    int count; // play this many times in a row
    char voice[VOICE_NAME]; // empty = voice of the TTS line
} Rule;
typedef struct { Rule *items; int count, room; } Rules;

static bool same_rule(const Rule *a, const Rule *b) {
    return a->sound == b->sound && a->start == b->start && a->end == b->end && a->interval == b->interval
        && a->speed == b->speed && a->count == b->count && same(a->text, b->text) && same(a->voice, b->voice);
}

/// The cells of a table line. All of them are parts of `buffer`. Give it back with `free(cells.buffer)`.
typedef struct { char *buffer; char *at[CELLS]; } Cells;

/// Missing cells are empty.
static Cells split_row(const char *line) {
    Cells cells = {.buffer = copy_text(line)};
    char *rest = cells.buffer;
    for (int i = 0; i < CELLS; i++) {
        char *end = rest + strcspn(rest, "|");
        char *next = *end ? end + 1 : end;
        *end = 0;
        cells.at[i] = trim(rest);
        rest = next;
    }
    // old files have quotes
    static const char *const QUOTES[] = {"\"", "\u201c", "\u201d", "\"", "\u201c", "\u201d"};
    char *text = cells.at[TEXT_CELL];
    for (int i = 0; i < count_of(QUOTES); i++) {
        while (starts_with(text, QUOTES[i])) text += strlen(QUOTES[i]);
        while (ends_with(text, QUOTES[i])) text[strlen(text) - strlen(QUOTES[i])] = 0;
    }
    cells.at[TEXT_CELL] = text;
    return cells;
}

static bool is_digits(const char *text) { return *text && text[strspn(text, "0123456789")] == 0; }

/// Only digits. Return false if it is not a number, or too big.
static bool read_number(const char *text, long long *out) {
    if (!is_digits(text)) return false;
    *out = strtoll(text, NULL, 10); // the biggest one if it does not fit
    return *out <= UINT32_MAX;
}

/// "02:30" -> 150
static bool read_time(const char *text, long long *out) {
    bool minus = *text == '-';
    while (*text == '-') text++;
    if (strlen(text) > 60 || count_letter(text, ':') != 1) return false;
    char minutes[64];
    set_text(minutes, text);
    char *seconds = strchr(minutes, ':');
    *seconds++ = 0;
    long long a, b;
    if (!read_number(trim(minutes), &a) || !read_number(trim(seconds), &b)) return false;
    *out = minus ? -(a * 60 + b) : a * 60 + b;
    return true;
}

/// "x1.5" -> 1.5
static bool read_speed(const char *text, double *out) {
    char number[64];
    if (strlen(text) >= sizeof number) return false;
    set_text(number, text);
    lower(number);
    char *start = number;
    while (*start == 'x' || *start == ' ') start++;
    for (size_t size = strlen(start); size > 0 && (start[size - 1] == 'x' || start[size - 1] == ' '); size--) {
        start[size - 1] = 0;
    }
    *out = 1.0;
    if (!*start) return true;
    if (start[strspn(start, "0123456789.e+-")]) return false; // strtod knows more, like "nan"
    char *end;
    *out = strtod(start, &end);
    return end != start && !*end && *out > 0.0 && *out < 100.0;
}

/// Voice id -> voice name. A name stays a name. NULL = unknown id.
static const char *read_voice(const char *text, const Voices *voices) {
    if (!is_digits(text)) return strlen(text) < VOICE_NAME ? text : NULL;
    long long id;
    if (!read_number(text, &id)) return NULL;
    for (int i = 0; i < voices->count; i++) if (voices->items[i].id == id) return voices->items[i].name;
    return NULL;
}

static bool read_cells(char *const cells[CELLS], const Voices *voices, Rule *rule) {
    *rule = (Rule){.end = NEVER, .count = 1};
    const char *text = cells[TEXT_CELL];
    size_t size = strlen(text);
    if (size == 0 || size >= RULE_TEXT) return false;
    set_text(rule->text, text);
    if (size > 2 && text[0] == '[' && text[size - 1] == ']') {
        if (_stricmp(text, "[beep]") == 0) rule->sound = BEEP;
        else if (_stricmp(text, "[ping]") == 0) rule->sound = PING;
        else return false;
    }
    if (*cells[START] && !read_time(cells[START], &rule->start)) return false;
    if (*cells[END] && !same(cells[END], "inf") && !read_time(cells[END], &rule->end)) return false;
    if (*cells[INTERVAL] && !read_time(cells[INTERVAL], &rule->interval)) return false;
    if (!read_speed(cells[SPEED], &rule->speed)) return false;
    long long count = 1;
    if (*cells[COUNT] && !read_number(cells[COUNT], &count)) return false;
    const char *voice = read_voice(cells[TTS], voices);
    if (!voice || rule->interval < 0 || count < 1 || count > 20) return false;
    rule->count = (int)count;
    set_text(rule->voice, voice);
    return true;
}

/// Return false for a bad line.
static bool read_rule(const char *line, const Voices *voices, Rule *rule) {
    if (!strchr(line, '|')) return false;
    Cells cells = split_row(line);
    bool good = read_cells(cells.at, voices, rule);
    free(cells.buffer);
    return good;
}

/// True if this rule will not play again in this match.
static bool is_ended(const Rule *rule, bool in_match, long long clock) {
    if (!in_match || clock < rule->start) return false;
    if (rule->interval == 0) return clock > rule->start; // only once
    long long times = (clock - rule->start) / rule->interval + 1;
    return clock > rule->end || rule->start + times * rule->interval > rule->end;
}

/// The line with the column names.
static bool is_header(const char *line) {
    if (count_letter(line, '|') < 2) return false;
    char *copy = copy_text(line);
    char *second = strchr(copy, '|');
    *second++ = 0;
    second[strcspn(second, "|")] = 0;
    // spaces only after "reminder", the line is trimmed
    bool good = starts_with(copy, "reminder") && same(trim(copy), "reminder") && same(trim(second), "start");
    free(copy);
    return good;
}

/// "TTS: 1" -> "1". NULL = another line. The line must be trimmed.
static const char *read_tts(const char *line) {
    if (strchr(line, '|') || _strnicmp(line, "TTS:", 4) != 0) return NULL;
    line += 4;
    while (is_space(*line)) line++;
    return line;
}

/// Empty lines instead of comment blocks, so line numbers stay the same. Give it back with `free`.
static char *strip_comments(const char *text) {
    Text result = {};
    for (const char *start; (start = strstr(text, "/*")); ) {
        const char *close = strstr(start + 2, "*/");
        if (!close) break;
        add_part(&result, text, start - text);
        for (; start < close; start++) if (*start == '\n') add_text(&result, "\n");
        text = close + 2;
    }
    add_text(&result, text);
    return result.data;
}

static const char *skip_bom(const char *text) { return starts_with(text, "\ufeff") ? text + 3 : text; }

/// Ids and names of TTS_options.txt.
static Voices parse_options(const char *text) {
    Voices voices = {};
    Lines lines = lines_split(skip_bom(text));
    for (int i = 0; i < lines.count; i++) {
        if (!strchr(lines.items[i], '|')) continue;
        Cells cells = split_row(lines.items[i]);
        Voice voice = {};
        if (read_number(cells.at[0], &voice.id)) {
            set_text(voice.name, cells.at[1]);
            push(&voices, voice);
        }
        free(cells.buffer);
    }
    lines_free(&lines);
    return voices;
}

static Voices read_options(void) {
    char path[PATH_SIZE + 20];
    snprintf(path, sizeof path, "%s/TTS_options.txt", root);
    char *text = read_file(path);
    Voices voices = parse_options(text ? text : "");
    free(text);
    return voices;
}
