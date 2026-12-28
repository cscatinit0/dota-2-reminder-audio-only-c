// Reads the lines of a reminder file.
#pragma once
#include "win.c"

constexpr long long NEVER = LLONG_MAX; // value of `end` if the reminder never ends
constexpr int RULE_TEXT = 1000; // bytes. A row with a longer text is a bad line
constexpr int VOICE_NAME = 200;

enum { TEXT_CELL, START, END, INTERVAL, SPEED, COUNT, TTS, SIDE, VOLUME, ROLE, CELLS };
/// Column names in the order of the file.
static const char *const COLUMNS[CELLS] = {
    "reminder", "start", "end", "interval", "reading speed", "count", "TTS", "side", "volume", "role",
};
constexpr int OLD_CELLS = 7; // older files have no side, volume and role

typedef enum { SPEECH, BEEP, PING } Sound;

/// Team that a rule is for. The team of the player is RADIANT or DIRE.
typedef enum { COMMON, RADIANT, DIRE } Side;

/// Roles of the player. A rule can also be for all of them: common, or empty.
static const char *const ROLES[] = {"hard support", "support", "mid lane", "safe lane", "off lane"};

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
    Side side;
    int volume; // percent of the volume of the app, 0 to 100
    const char *role; // one of ROLES, empty = common
} Rule;
typedef struct { Rule *items; int count, room; } Rules;

static bool same_rule(const Rule *a, const Rule *b) {
    return a->sound == b->sound && a->start == b->start && a->end == b->end && a->interval == b->interval
        && a->speed == b->speed && a->count == b->count && a->side == b->side && a->volume == b->volume
        && same(a->role, b->role) && same(a->text, b->text) && same(a->voice, b->voice);
}

/// The cells of a table line. All of them are parts of `buffer`. Give it back with `free(cells.buffer)`.
typedef struct { char *buffer; char *at[CELLS]; } Cells;

static bool is_digits(const char *text) { return *text && text[strspn(text, "0123456789")] == 0; }

/// Only digits. Return false if it is not a number, or too big.
static bool read_number(const char *text, long long *out) {
    if (!is_digits(text)) return false;
    *out = strtoll(text, NULL, 10); // the biggest one if it does not fit
    return *out <= UINT32_MAX;
}

/// "50%" or "50" -> 50. Return false if it is not 0 to 100.
static bool read_percent(const char *text, int *out) {
    char part[20];
    size_t size = strlen(text);
    if (size >= sizeof part) return false;
    set_text(part, text);
    if (size > 0 && part[size - 1] == '%') part[size - 1] = 0;
    long long number;
    if (!read_number(trim(part), &number) || number > 100) return false;
    *out = (int)number;
    return true;
}

/// How the table and the file show a volume: "50" -> "50%", and 100 is empty. Wrong text stays. The text can get 1 byte
/// longer.
static void clean_percent(char *text) {
    int number;
    if (!read_percent(text, &number)) return;
    if (number == 100) *text = 0;
    else sprintf(text, "%d%%", number);
}

/// "Dire" -> DIRE, empty = COMMON. Return false if it is wrong.
static bool read_side(const char *text, Side *out) {
    if (!*text || _stricmp(text, "common") == 0) *out = COMMON;
    else if (_stricmp(text, "radiant") == 0) *out = RADIANT;
    else if (_stricmp(text, "dire") == 0) *out = DIRE;
    else return false;
    return true;
}

/// The text of ROLES, empty = common. NULL = wrong.
static const char *read_role(const char *text) {
    if (!*text || _stricmp(text, "common") == 0) return "";
    for (int i = 0; i < count_of(ROLES); i++) if (_stricmp(text, ROLES[i]) == 0) return ROLES[i];
    return NULL;
}

/// Missing cells are empty, and so are side and role "common" and the volume "100%".
static Cells split_row(const char *line) {
    size_t size = strlen(line);
    constexpr int PERCENT = 20;
    Cells cells = {.buffer = make(size + 1 + PERCENT)};
    memcpy(cells.buffer, line, size + 1);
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
    if (_stricmp(cells.at[SIDE], "common") == 0) *cells.at[SIDE] = 0;
    if (_stricmp(cells.at[ROLE], "common") == 0) *cells.at[ROLE] = 0;
    if (strlen(cells.at[VOLUME]) < PERCENT - 1) { // it can get longer, so it moves behind the line
        char *percent = cells.buffer + size + 1;
        memcpy(percent, cells.at[VOLUME], strlen(cells.at[VOLUME]) + 1);
        clean_percent(percent);
        cells.at[VOLUME] = percent;
    }
    return cells;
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
    *rule = (Rule){.end = NEVER, .count = 1, .volume = 100, .role = ""};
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
    if (!read_side(cells[SIDE], &rule->side)) return false;
    if (*cells[VOLUME] && !read_percent(cells[VOLUME], &rule->volume)) return false;
    const char *role = read_role(cells[ROLE]);
    if (!role) return false;
    rule->role = role;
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

/// True if this rule plays for a player of this team with this role.
static bool is_for(const Rule *rule, Side team, const char *role) {
    return (rule->side == COMMON || rule->side == team) && (!*rule->role || same(rule->role, role));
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
