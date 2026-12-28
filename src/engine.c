// The game clock and the reminders. It gets every time as a parameter, so tests need no waiting.
#pragma once
#include "json.c"
#include "rules.c"

// seconds without data from Dota until the match counts as over. Dota can be silent for 12 seconds
constexpr double LOST = 15.0;
constexpr double LOST_PAUSED = 45.0; // the same while paused: with an old .cfg Dota sends only every 30 seconds then

typedef enum { DAY_UNKNOWN, DAY, NIGHT } Day;

/// File on disk and its last change. -1 = it does not exist.
typedef struct { char path[PATH_SIZE]; long long changed; } FileTime;

/// Something to play now.
typedef struct {
    Sound sound;
    char text[RULE_TEXT];
    double speed;
    int count;
    char voice[VOICE_NAME];
    int volume; // percent of the volume of the app
    int preview; // number of this preview, 0 = reminder of the match
} Play;
typedef struct { Play *items; int count, room; } Plays;

/// What was played at a game time.
typedef struct {
    bool is_zero; // "Clock is 0 seconds.", it has no rule
    Rule rule;
    long long time;
} Said;

/// One message of Dota.
typedef struct {
    bool running; // a match is on
    long long clock;
    char id[40];
    bool paused;
    Day day;
} GameData;

/// All times are seconds of the PC.
typedef struct {
    char hero[NAME_SIZE]; // chosen in the window
    Side team; // chosen in the window, RADIANT or DIRE
    const char *role; // chosen in the window, one of ROLES
    bool in_match;
    long long clock; // only in a match
    Day day;
    Rules fired; // rules that just played, the window takes them out and lets them glow
    Rules rules; // of the loaded file
    char voice[VOICE_NAME]; // of the TTS line
    bool has_file; // false = read the file again
    FileTime file;
    struct { Said *items; int count, room; } said;
    long long last_clock;
    char last_match[40];
    // exact clock at a PC time
    double sync_clock;
    double sync_time;
    double heard; // time of last data
    bool runs; // false = paused
    bool behind; // Dota sends an older clock than ours since this time
    double behind_since;
} Engine;

static Engine new_engine(void) {
    return (Engine){.hero = "default", .team = RADIANT, .role = ROLES[0], .last_match = "0"};
}

/// File of this hero, or default.txt.
static FileTime find_file(const char *hero) {
    FileTime file;
    snprintf(file.path, sizeof file.path, "%s/reminders/%s.txt", root, hero);
    file.changed = changed(file.path);
    if (file.changed == -1) {
        snprintf(file.path, sizeof file.path, "%s/reminders/default.txt", root);
        file.changed = changed(file.path);
    }
    return file;
}

static bool same_file(const FileTime *a, const FileTime *b) {
    return a->changed == b->changed && same(a->path, b->path);
}

/// Return false if this is not JSON.
static bool read_game_data(const char *body, GameData *data) {
    *data = (GameData){.id = "0"};
    body = json_space(body);
    if (!json_skip(body, 0)) return false;
    const char *map = json_field(body, "map");
    if (!map) return true;
    char text[60];
    json_text(map, "game_state", text, sizeof text);
    // pre game = 90 seconds before 0:00
    if (!same(text, "DOTA_GAMERULES_STATE_PRE_GAME") && !same(text, "DOTA_GAMERULES_STATE_GAME_IN_PROGRESS")) {
        return true;
    }
    data->running = true;
    json_text(map, "clock_time", text, sizeof text);
    data->clock = strtol(text, NULL, 10);
    json_text(map, "matchid", text, sizeof text);
    if (*text) set_text(data->id, text);
    data->paused = json_bool(map, "paused") == 1;
    // Dota says if it is day. Do not count minutes: Night Stalker and other heroes change day and night
    int light = json_bool(map, "daytime");
    if (light != -1) data->day = light == 1 && json_bool(map, "nightstalker_night") != 1 ? DAY : NIGHT;
    return true;
}

/// Dota cuts off the decimals: 100 is 100.0 to 100.99, but in the countdown -49 is -49.99 to -49.0,
/// and 0 is -0.99 to 0.99.
static double lowest(long long clock) { return clock > 0 ? (double)clock : (double)clock - 1.0; }
static double highest(long long clock) { return clock < 0 ? (double)clock : (double)clock + 1.0; }

/// Load the file of the hero, or default.txt. Return if all is right, and write a text to speak.
static bool load_rules(Engine *e, char *say, size_t size) {
    e->file = find_file(e->hero);
    e->has_file = true;
    drop(&e->rules);
    e->voice[0] = 0;
    char *data = read_file(e->file.path);
    if (!data) {
        snprintf(say, size, "No reminder file.");
        return false;
    }
    char name[NAME_SIZE];
    set_text(name, file_name(e->file.path));
    name[strlen(name) - 4] = 0; // without .txt
    if (!same(name, e->hero)) print("No %s.txt, using default.txt\n", e->hero);
    Voices voices = read_options();
    char *text = strip_comments(skip_bom(data));
    Lines lines = lines_split(text);
    bool all_good = true;
    for (int i = 0; i < lines.count; i++) {
        const char *line = trim(lines.items[i]);
        if (!*line || starts_with(line, "//") || is_header(line)) continue;
        bool good;
        const char *tts = read_tts(line);
        if (tts) {
            const char *voice = read_voice(tts, &voices);
            good = voice != NULL;
            if (good) set_text(e->voice, voice);
        } else {
            Rule rule;
            good = read_rule(line, &voices, &rule);
            if (good) push(&e->rules, rule);
        }
        if (!good) {
            print("BAD LINE: %s\n", line);
            all_good = false;
        }
    }
    print("Loaded %s.txt: %d reminders\n", name, e->rules.count);
    snprintf(say, size, "%s reminders %s", name, all_good ? "ready." : "have a bad line.");
    lines_free(&lines);
    drop(&voices);
    free(text);
    free(data);
    return all_good;
}

/// True once, in the 5 seconds after `time`. Without a rule it is "Clock is 0 seconds."
static bool is_due(Engine *e, const Rule *rule, long long time, long long clock) {
    if (clock < time || clock >= time + 5) return false;
    for (int i = 0; i < e->said.count; i++) {
        const Said *said = &e->said.items[i];
        if (said->time == time && said->is_zero == !rule && (!rule || same_rule(&said->rule, rule))) return false;
    }
    push(&e->said, (Said){.is_zero = !rule, .rule = rule ? *rule : (Rule){}, .time = time});
    return true;
}

/// What to play now, in the order of the file.
static Plays play_due(Engine *e, long long clock, const char *say) {
    Plays plays = {};
    Play first = {.speed = 1.0, .count = 1, .volume = 100};
    set_text(first.voice, e->voice);
    set_text(first.text, say);
    if (is_due(e, NULL, 0, clock)) {
        // read the real clock at game start, to confirm sync
        snprintf(first.text, sizeof first.text, "%s%sClock is %lld seconds.", say, *say ? " " : "", clock);
    }
    if (*first.text) push(&plays, first);
    for (int i = 0; i < e->rules.count; i++) {
        const Rule *rule = &e->rules.items[i];
        if (clock < rule->start || !is_for(rule, e->team, e->role)) continue;
        long long number = rule->interval > 0 ? (clock - rule->start) / rule->interval : 0;
        long long due = rule->start + number * rule->interval;
        if (due > rule->end || !is_due(e, rule, due, clock)) continue;
        if (rule->sound != SPEECH && clock - due > 2) continue; // late beep is wrong beep
        Play play = {.sound = rule->sound, .speed = rule->speed, .count = rule->count, .volume = rule->volume};
        set_text(play.text, rule->text);
        set_text(play.voice, *rule->voice ? rule->voice : e->voice);
        push(&plays, play);
        push(&e->fired, *rule);
    }
    return plays;
}

/// Game clock right now, with parts of a second.
static double exact_clock(const Engine *e, double time) {
    return e->runs ? e->sync_clock + time - e->sync_time : e->sync_clock;
}

/// Correct our own clock with the one of Dota. Every message only says between which times the clock is, and the first
/// one after a new second makes it exact. It comes a bit late, so our clock can be 0.1 seconds ahead of it.
static void set_clock(Engine *e, long long clock, bool stopped, double time) {
    double low = lowest(clock), high = highest(clock);
    double exact = exact_clock(e, time);
    if (!e->in_match || exact < low || exact > high + 1.0) exact = low;
    e->sync_clock = fmin(exact, high + 0.1);
    e->sync_time = time;
    e->runs = !stopped;
}

/// Seconds until the game clock changes, or -1 if it does not run.
static double next_second(const Engine *e, double time) {
    if (!e->in_match || !e->runs) return -1.0;
    double exact = exact_clock(e, time);
    return 1.0 - (exact - floor(exact));
}

static void end_match(Engine *e) {
    e->in_match = false;
    e->day = DAY_UNKNOWN;
}

/// Dota sometimes sends nothing for more than 10 seconds. So count the seconds here, Dota only corrects them.
static Plays count_seconds(Engine *e, double time) {
    if (!e->in_match) return (Plays){};
    if (time - e->heard > (e->runs ? LOST : LOST_PAUSED)) {
        end_match(e); // disconnected, or Dota was closed
        return (Plays){};
    }
    long long clock = (long long)floor(exact_clock(e, time));
    if (clock == e->clock) return (Plays){};
    e->clock = clock;
    return play_due(e, clock, "");
}

/// One message of Dota.
static Plays use_game_data(Engine *e, const GameData *data, double time) {
    if (!data->running) {
        end_match(e);
        return (Plays){};
    }
    // after 11 seconds of silence Dota first sends an old clock: ignore it. If it is still behind after 1 second,
    // it is right
    e->heard = time;
    bool behind = e->in_match && same(data->id, e->last_match) && !data->paused
        && highest(data->clock) + 0.3 < exact_clock(e, time);
    if (behind) {
        if (!e->behind) e->behind_since = time;
        e->behind = true;
        if (time - e->behind_since < 1.0) return (Plays){};
    } else {
        e->behind = false;
    }
    // Dota repeats the same clock: it does not run
    bool stopped = data->paused || (data->clock == e->last_clock && (behind || !e->runs));
    // same id after disconnect: keep everything. Bot and demo games have match id 0: new match = clock went back
    if (!same(data->id, e->last_match) || (same(data->id, "0") && data->clock < e->last_clock - 5)) drop(&e->said);
    set_text(e->last_match, data->id);
    e->last_clock = data->clock;
    char say[NAME_SIZE + 40] = "";
    FileTime file = find_file(e->hero);
    if (!e->in_match) {
        load_rules(e, say, sizeof say); // match start
    } else if (!e->has_file || !same_file(&e->file, &file)) {
        // other hero or edited file: load again, speak only if something is wrong
        if (load_rules(e, say, sizeof say)) say[0] = 0;
    }
    set_clock(e, data->clock, stopped, time);
    e->in_match = true;
    e->clock = (long long)floor(exact_clock(e, time));
    e->day = data->day;
    return play_due(e, e->clock, say);
}
