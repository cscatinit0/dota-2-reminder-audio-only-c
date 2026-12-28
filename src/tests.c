// Tests of everything that needs no window. Run test.bat. The files are in a folder in %TEMP%.
#include "gui.c"
#include "prepare.c"
#include "setup.c"

static int failed, checks;

#define check(...) (checks++, (__VA_ARGS__) ? (void)0 : (failed++, printf("FAILED line %d: %s\n", __LINE__, #__VA_ARGS__), (void)0))

static const Voices NO_VOICES;
static char folder[PATH_SIZE]; // for all files of the tests

// -------------------------------------------------------------------- helpers

/// Path in the folder of the tests.
static const char *in_folder(const char *name) {
    static char paths[4][PATH_SIZE + 200];
    static int next;
    char *path = paths[next++ % 4];
    snprintf(path, sizeof paths[0], "%s/%s", folder, name);
    return path;
}

/// Write a file, and make the folders above it.
static void put(const char *name, const char *text) {
    char path[PATH_SIZE];
    set_text(path, in_folder(name));
    *strrchr(path, '/') = 0;
    make_folder(path);
    check(write_file(in_folder(name), text));
}

static bool has_text(const char *name, const char *wanted) {
    char *text = read_file(in_folder(name));
    bool good = text && same(text, wanted);
    free(text);
    return good;
}

/// Delete a folder with everything in it.
static void delete_folder(const char *path) {
    Lines names = list_folder(path);
    for (int i = 0; i < names.count; i++) {
        char full[PATH_SIZE];
        snprintf(full, sizeof full, "%s/%s", path, names.items[i]);
        if (is_folder(full)) {
            delete_folder(full);
        } else {
            wchar_t *words = wide(full);
            DeleteFileW(words);
            free(words);
        }
    }
    lines_free(&names);
    wchar_t *words = wide(path);
    RemoveDirectoryW(words);
    free(words);
}

/// Every engine gets its own folder with this default.txt.
static Engine engine_with(const char *text) {
    static int number;
    char name[60];
    snprintf(name, sizeof name, "engine%d/reminders/default.txt", ++number);
    put(name, text);
    snprintf(name, sizeof name, "engine%d", number);
    set_text(root, in_folder(name));
    return new_engine();
}

static GameData game_data(long long clock, const char *id) {
    char json[300];
    snprintf(json, sizeof json, "{\"map\": {\"clock_time\": %lld, \"matchid\": \"%s\", \"game_state\": "
        "\"DOTA_GAMERULES_STATE_GAME_IN_PROGRESS\", \"daytime\": true}}", clock, id);
    GameData data;
    check(read_game_data(json, &data));
    return data;
}

/// True if these texts play, like "a, b".
static bool plays(Plays list, const char *wanted) {
    Text text = {};
    add_text(&text, "");
    for (int i = 0; i < list.count; i++) {
        if (i > 0) add_text(&text, ", ");
        add_text(&text, list.items[i].text);
    }
    bool good = same(text.data, wanted);
    if (!good) printf("plays: %s\n", text.data);
    free(text.data);
    drop(&list);
    return good;
}

static bool send_clock(Engine *e, long long clock, const char *id, double time, const char *wanted) {
    GameData data = game_data(clock, id);
    return plays(use_game_data(e, &data, time), wanted);
}

/// Add clock and text of everything that plays.
static void add_plays(Text *text, long long clock, Plays list) {
    for (int i = 0; i < list.count; i++) {
        char line[RULE_TEXT + 30];
        snprintf(line, sizeof line, "%lld %s\n", clock, list.items[i].text);
        add_text(text, line);
    }
    drop(&list);
}

/// Everything that plays while Dota sends data every second.
static bool match_plays(Engine *e, long long from, long long to, const char *id, const char *wanted) {
    Text text = {};
    add_text(&text, "");
    for (long long clock = from; clock <= to; clock++) {
        double time = clock + 1000.5;
        add_plays(&text, clock, count_seconds(e, time));
        GameData data = game_data((long long)trunc(clock + 0.5), id); // middle of the second, -4.5 comes as -4
        add_plays(&text, clock, use_game_data(e, &data, time));
    }
    bool good = same(text.data, wanted);
    if (!good) printf("match:\n%s", text.data);
    free(text.data);
    return good;
}

static void close_engine(Engine *e) {
    drop(&e->rules);
    drop(&e->fired);
    drop(&e->said);
}

// -------------------------------------------------------------------- rules

static void test_times(void) {
    long long time;
    check(read_time("02:30", &time) && time == 150);
    check(read_time("001:48", &time) && time == 108);
    check(read_time("-01:00", &time) && time == -60);
    static const char *const BAD[] = {"", "5", "a:b", "1:2:3", ":", "99999999999999999999:00"};
    for (int i = 0; i < count_of(BAD); i++) check(!read_time(BAD[i], &time));
}

static void test_rules(void) {
    Rule rule;
    check(read_rule("\u201cping runes\u201d | | | 02:00 | X2", &NO_VOICES, &rule));
    check(same(rule.text, "ping runes") && rule.sound == SPEECH && rule.start == 0 && rule.end == NEVER);
    check(rule.interval == 120 && rule.speed == 2.0 && rule.count == 1);
    check(read_rule("[PING] | 01:00 | 05:00 | | | 3 | |", &NO_VOICES, &rule) && rule.sound == PING && rule.count == 3);
    Voice zira = {2, "Zira"};
    Voices voices = {&zira, 1, 1};
    check(read_rule("a | | | | | | 2", &voices, &rule) && same(rule.voice, "Zira"));
    static const char *const BAD[] = {
        "text", " | 00:00", "[boop] | 00:00", "a | 5", "a | | | -1:00", "a | | | | x0", "a | | | | nan",
        "a | | | | 0x10", "a | | | | x100", "a | | | | | 0", "a | | | | | 21", "a | | | | | | 999999",
        "a | | | | | | | top", "a | | | | | | | | 101", "a | | | | | | | | x%",
    };
    for (int i = 0; i < count_of(BAD); i++) check(!read_rule(BAD[i], &voices, &rule));
    char text[RULE_TEXT + 10];
    memset(text, 'a', sizeof text);
    strcpy(text + RULE_TEXT, "|");
    check(!read_rule(text, &NO_VOICES, &rule)); // too long
    check(read_rule(text + 1, &NO_VOICES, &rule));
}

static bool cell_is(const char *line, int column, const char *wanted) {
    Cells cells = split_row(line);
    bool good = same(cells.at[column], wanted);
    free(cells.buffer);
    return good;
}

static void test_side_and_volume(void) {
    Rule rule;
    check(read_rule("a | | | | | | | Dire |", &NO_VOICES, &rule) && rule.side == DIRE);
    check(is_for(&rule, DIRE, "support") && !is_for(&rule, RADIANT, "support"));
    check(read_rule("a | 00:10", &NO_VOICES, &rule) && rule.volume == 100);
    check(is_for(&rule, RADIANT, "support") && is_for(&rule, DIRE, "mid lane") && same(rule.role, ""));
    check(read_rule("a | | | | | | | | 50 |", &NO_VOICES, &rule) && rule.volume == 50);
    check(cell_is("a | | | | | | | Common |", SIDE, ""));
    check(cell_is("a | | | | | | | | 50", VOLUME, "50%"));
    check(cell_is("a||||||||5", VOLUME, "5%"));
    check(cell_is("a | | | | | | | | 100 %", VOLUME, ""));
}

static void test_role(void) {
    Rule rule;
    check(read_rule("a | | | | | | | dire | | Mid Lane |", &NO_VOICES, &rule) && same(rule.role, "mid lane"));
    check(is_for(&rule, DIRE, "mid lane"));
    check(!is_for(&rule, DIRE, "support") && !is_for(&rule, RADIANT, "mid lane"));
    check(!read_rule("a | | | | | | | | | jungle", &NO_VOICES, &rule));
    check(cell_is("a | | | | | | | | | COMMON |", ROLE, ""));
    check(cell_is("a||||||||5|mid lane", VOLUME, "5%") && cell_is("a||||||||5|mid lane", ROLE, "mid lane"));
}

static void test_ended(void) {
    Rule rule;
    check(read_rule("a | 01:00 | 05:00 | 02:00", &NO_VOICES, &rule));
    check(!is_ended(&rule, false, 999) && !is_ended(&rule, true, 0) && !is_ended(&rule, true, 299));
    check(is_ended(&rule, true, 300));
    check(read_rule("a | 01:00", &NO_VOICES, &rule));
    check(!is_ended(&rule, true, 60) && is_ended(&rule, true, 61));
}

static void test_other_lines(void) {
    check(is_header("reminder   | start | end") && !is_header("reminder | 00:00 |") && !is_header("reminder | start"));
    check(same(read_tts("tts:  4"), "4") && !read_tts("TTS: a | b") && !read_tts("äöü"));
    char *text = strip_comments("a /* b\nc */ d\n/* open");
    check(same(text, "a \n d\n/* open"));
    free(text);
}

static void test_json(void) {
    static const char GOOD[] = " {\"a\": [1, {\"map\": 2}, \"\\\"}\"], \"map\": {\"x\": -5, \"y\": \"z\", \"t\": true}} ";
    char text[20];
    check(json_skip(GOOD, 0));
    const char *map = json_field(GOOD + 1, "map");
    check(map && *map == '{');
    json_text(map, "x", text, sizeof text);
    check(same(text, "-5"));
    json_text(map, "y", text, sizeof text);
    check(same(text, "z"));
    json_text(map, "nothing", text, sizeof text);
    check(!*text && json_bool(map, "t") == 1 && json_bool(map, "x") == -1);
    static const char *const BAD[] = {"", "{", "{nonsense", "{\"a\"}", "{\"a\": }", "[1, 2", "\"open", "\"a\\", "[1 2]"};
    for (int i = 0; i < count_of(BAD); i++) check(!json_skip(BAD[i], 0));
    char deep[2000];
    memset(deep, '[', sizeof deep);
    deep[sizeof deep - 1] = 0;
    check(!json_skip(deep, 0));
}

// -------------------------------------------------------------------- engine

static void test_match(void) {
    Engine e = engine_with("/* x\n*/\nreminder | start | end |\n[beep] | 00:00 | 01:00 | 00:30\n"
        "//off | 00:00 | | | | | |\nonce | -00:05\nb | 00:30");
    check(match_plays(&e, -10, 200, "7", "-10 default reminders ready.\n-5 once\n0 Clock is 0 seconds.\n0 [beep]\n"
        "30 [beep]\n30 b\n60 [beep]\n"));
    check(e.fired.count == 5 && e.day == DAY);
    // disconnect with the same id plays nothing again, another id does
    e.in_match = false;
    check(match_plays(&e, 30, 32, "7", "30 default reminders ready.\n"));
    e.in_match = false;
    check(match_plays(&e, 30, 32, "8", "30 default reminders ready.\n30 [beep]\n30 b\n"));
    close_engine(&e);
}

static void test_team(void) {
    Engine e = engine_with("a | 00:10 | | | | | | | 40%\nr | 00:10 | | | | | | radiant\nd | 00:10 | | | | | | dire");
    check(send_clock(&e, 5, "1", 0.0, "default reminders ready."));
    Plays list = count_seconds(&e, 5.5);
    check(list.count == 2 && list.items[0].volume == 40 && list.items[1].volume == 100);
    check(plays(list, "a, r"));
    e.team = DIRE; // during the match, the rule can be a bit late
    check(plays(count_seconds(&e, 6.5), "d"));
    check(plays(count_seconds(&e, 7.5), ""));
    close_engine(&e);
}

static void test_role_plays(void) {
    Engine e = engine_with("a | 00:10\nh | 00:10 | | | | | | | | hard support\nm | 00:10 | | | | | | | | mid lane\n"
        "d | 00:10 | | | | | | dire | | mid lane");
    check(send_clock(&e, 5, "1", 0.0, "default reminders ready."));
    check(plays(count_seconds(&e, 5.5), "a, h"));
    e.role = "mid lane";
    check(plays(count_seconds(&e, 6.5), "m"));
    e.team = DIRE; // a rule with both needs both
    check(plays(count_seconds(&e, 7.5), "d"));
    close_engine(&e);
}

static void test_counts_alone(void) {
    Engine e = engine_with("a | 01:45");
    check(send_clock(&e, 100, "1", 0.0, "default reminders ready."));
    check(plays(count_seconds(&e, 5.01), "a"));
    check(plays(count_seconds(&e, 11.0), ""));
    check(send_clock(&e, 100, "1", 11.5, "") && e.clock == 111); // old
    check(send_clock(&e, 112, "1", 12.2, "") && e.clock == 112 && e.runs);
    check(send_clock(&e, 50, "1", 13.0, ""));
    check(send_clock(&e, 51, "1", 14.0, "") && e.clock == 51); // behind again: it is right
    check(plays(count_seconds(&e, 30.0), "") && !e.in_match);
    close_engine(&e);
}

static void test_pause(void) {
    Engine e = engine_with("a | 05:00");
    check(send_clock(&e, 10, "1", 0.0, "default reminders ready."));
    GameData data = game_data(10, "1");
    data.paused = true;
    check(plays(use_game_data(&e, &data, 0.5), ""));
    check(next_second(&e, 5.0) < 0.0);
    check(plays(count_seconds(&e, 40.0), "") && e.in_match && e.clock == 10);
    check(plays(count_seconds(&e, 46.0), "") && !e.in_match);
    close_engine(&e);
}

static void test_late(void) {
    Engine e = engine_with("[beep] | 01:00\na | 01:00\nb | 00:55");
    check(send_clock(&e, 63, "0", 0.0, "default reminders ready., a")); // late speech plays, late beep does not
    // bot game: clock went back = new match
    e.in_match = false;
    check(send_clock(&e, 55, "0", 9.0, "default reminders ready., b"));
    close_engine(&e);
}

static void test_problems(void) {
    Engine e = engine_with("a | x");
    check(send_clock(&e, 63, "0", 0.0, "default reminders have a bad line."));
    set_text(root, in_folder("nothing"));
    check(send_clock(&e, 64, "0", 1.0, "No reminder file."));
    GameData data;
    check(read_game_data("{}", &data) && plays(use_game_data(&e, &data, 2.0), "") && !e.in_match);
    check(!read_game_data("{nonsense", &data) && !read_game_data("", &data));
    close_engine(&e);
}

static void test_reload(void) {
    Engine e = engine_with("a | 00:10");
    char name[PATH_SIZE], options[PATH_SIZE + 20];
    snprintf(options, sizeof options, "%s/TTS_options.txt", root);
    snprintf(name, sizeof name, "%s/reminders/pudge.txt", root);
    check(write_file(options, "id | voice\n1  | Hazel | en-GB | Female\n"));
    check(write_file(name, "TTS: 1\nhook | 00:10"));
    check(send_clock(&e, 5, "1", 0.0, "default reminders ready."));
    set_text(e.hero, "pudge");
    check(send_clock(&e, 6, "1", 1.0, ""));
    Plays list = count_seconds(&e, 5.5);
    check(list.count == 1 && same(list.items[0].voice, "Hazel"));
    check(plays(list, "hook"));
    check(write_file(name, "hook | bad"));
    e.file.changed--; // both changes can have the same time here
    check(send_clock(&e, 11, "1", 6.0, "pudge reminders have a bad line."));
    close_engine(&e);
}

/// Largest error of our clock from 2 seconds after the start, if Dota sends every `step` seconds and the first message
/// comes `late` seconds after the clock changed.
static double worst_error(double step, double late, double ahead) {
    Engine e = engine_with("a | 90:00");
    double worst = 0.0;
    for (int i = 0; i < 400; i++) {
        double time = late + i * step; // game clock is 100 + time
        GameData data = game_data(100 + (long long)floor(time), "1");
        Plays list = use_game_data(&e, &data, time);
        drop(&list);
        if (i == 0) e.sync_clock += ahead;
        if (time > 2.0) worst = fmax(worst, fabs(exact_clock(&e, time) - 100.0 - time));
    }
    close_engine(&e);
    return worst;
}

static void test_exact_clock(void) {
    // too far ahead is less exact: 0.1 seconds and the time between two messages
    check(worst_error(0.167, 0.5, 0.0) < 0.277);
    check(worst_error(0.167, 0.9, 0.0) < 0.277);
    check(worst_error(0.167, 0.0, 0.5) < 0.277);
}

static void test_countdown(void) {
    Engine e = engine_with("a | -00:03");
    Text said = {};
    for (int i = 0; i < 200; i++) {
        double time = -9.95 + i * 0.105; // of the game
        GameData data = game_data((long long)trunc(time), "1");
        add_plays(&said, (long long)floor(time), use_game_data(&e, &data, time + 100.0));
        if (time > -8.0) check(fabs(exact_clock(&e, time + 100.0) - time) < 0.12);
    }
    check(same(said.data, "-10 default reminders ready.\n-3 a\n0 Clock is 0 seconds.\n"));
    free(said.data);
    close_engine(&e);
}

// -------------------------------------------------------------------- reminder file

static const char FILE_TEXT[] = "// note\r\n/* a\r\nb | c */\r\n\r\n"
    "reminder | start | end   | interval | reading speed | count | voice |\r\n[beep]   | 00:00 | inf\r\n"
    "//off    | 00:10 | inf   |          |               |       |       |\r\n"
    "last     | 00:20 | inf   |          |               |       |       |\r\n";

static int count_disabled(const ReminderFile *f) {
    int count = 0;
    for (int i = 0; i < f->rows.count; i++) count += f->rows.items[i].disabled;
    return count;
}

static bool line_starts(const ReminderFile *f, int line, const char *start) {
    return starts_with(f->lines.items[line], start);
}

static void test_keeps_lines(void) {
    put("a.txt", FILE_TEXT);
    char *text = read_file(in_folder("a.txt"));
    ReminderFile file = parse_file(in_folder("b.txt"), text);
    free(text);
    check(file.rows.count == 3 && file.rows.items[0].line == 5 && file.rows.items[2].line == 7);
    check(count_disabled(&file) == 1 && file.rows.items[1].disabled);
    check(save_file(&file) && has_text("b.txt", FILE_TEXT) && changed(in_folder("b.txt.tmp")) == -1);
    free_file(&file);
}

static void test_new_columns(void) {
    ReminderFile file = parse_file("a.txt", FILE_TEXT);
    edit_cell(&file, 7, SIDE, "dire");
    char **lines = file.lines.items;
    check(same(lines[4], "reminder | start | end   | interval | reading speed | count | voice | side    |"));
    check(same(lines[7], "last     | 00:20 | inf   |          |               |       |       | dire    |"));
    check(same(lines[5], "[beep]   | 00:00 | inf"));
    toggle_row(&file, 7);
    check(count_disabled(&file) == 2 && same(file.rows.items[2].cells.at[SIDE], "dire"));
    edit_cell(&file, 7, SIDE, "");
    check(same(file.lines.items[7], "//last     | 00:20 | inf   |          |               |       |       |         |"));
    free_file(&file);

    file = parse_file("a.txt", FILE_TEXT);
    edit_cell(&file, 7, VOLUME, "50%");
    check(ends_with(file.lines.items[4], "| voice | side    | volume |"));
    check(ends_with(file.lines.items[7], "|       |         | 50%    |"));
    free_file(&file);

    file = parse_file("a.txt", FILE_TEXT);
    edit_cell(&file, 7, ROLE, "hard support");
    check(ends_with(file.lines.items[4], "| voice | side    | volume | role         |"));
    check(ends_with(file.lines.items[7], "|       |         |        | hard support |"));
    check(same(file.rows.items[2].cells.at[ROLE], "hard support"));
    free_file(&file);
}

static void test_edits_rows(void) {
    ReminderFile file = parse_file("a.txt", FILE_TEXT);
    toggle_row(&file, 5);
    check(same(file.lines.items[5], "//[beep]   | 00:00 | inf   |          |               |       |       |"));
    toggle_row(&file, 5);
    toggle_row(&file, 6);
    check(count_disabled(&file) == 0 && line_starts(&file, 6, "off "));
    toggle_all(&file);
    check(count_disabled(&file) == 3);
    toggle_all(&file);
    check(count_disabled(&file) == 0);

    add_row(&file, 6);
    check(count_disabled(&file) == 1 && file.rows.items[1].disabled);
    edit_cell(&file, 6, TEXT_CELL, "new");
    check(count_disabled(&file) == 0);
    check(same(file.lines.items[6], "new      | 00:00 | inf   |          |               |       |       |"));

    shift_row(&file, 5, file_end(&file));
    check(line_starts(&file, 8, "[beep]"));
    shift_row(&file, 8, 5);
    check(line_starts(&file, 5, "[beep]"));
    duplicate_row(&file, 5);
    delete_row(&file, 5);
    check(file.rows.count == 4);

    char voice[VOICE_NAME];
    set_file_voice(&file, "4");
    file_voice(&file, voice, sizeof voice);
    check(same(voice, "4") && same(file.lines.items[4], "TTS: 4"));
    set_file_voice(&file, "5");
    file_voice(&file, voice, sizeof voice);
    check(same(voice, "5") && file.rows.count == 4);
    free_file(&file);

    file = parse_file("a.txt", ""); // an empty file works too
    add_row(&file, file_end(&file));
    check(file.lines.count == 1 && file.rows.count == 1);
    delete_row(&file, 0);
    check(file.lines.count == 0);
    free_file(&file);
}

// -------------------------------------------------------------------- window

static void test_names(void) {
    char text[100];
    hero_id("Nature's Prophet", text, sizeof text);
    check(same(text, "natures_prophet"));
    hero_id(" Anti-Mage ", text, sizeof text);
    check(same(text, "anti_mage"));
    set_text(text, "3 Microsoft Zira");
    cut_voice_id(text);
    check(same(text, "3"));
    set_text(text, "Microsoft Zira");
    cut_voice_id(text);
    check(same(text, "Microsoft Zira"));
    clock_text(false, 5, text, sizeof text);
    check(same(text, "--:--"));
    clock_text(true, -65, text, sizeof text);
    check(same(text, "-01:05"));
    clock_text(true, 3661, text, sizeof text);
    check(same(text, "61:01"));
    Lines heroes = lines_split("Anti-Mage\nMagnus\nPudge"), found = search_names(&heroes, "ma");
    check(found.count == 2 && same(found.items[0], "Magnus") && same(found.items[1], "Anti-Mage"));
    lines_free(&heroes);
    lines_free(&found);
}

static void test_scrollbars(void) {
    Span bar = thumb(100, 0, 5, 10);
    check(bar.start == 0 && bar.size == 50);
    bar = thumb(100, 5, 5, 10);
    check(bar.start == 50 && bar.size == 50);
    bar = thumb(100, 0, 10, 5);
    check(bar.start == 0 && bar.size == 100);
}

static void test_hero_list(void) {
    put("heroes/reminders/pudge.txt", "");
    put("heroes/reminders/default.txt", "");
    put("heroes/reminders/my_hero.txt", "");
    set_text(root, in_folder("heroes"));
    Lines list = hero_list();
    check(same(list.items[0], "Default") && same(list.items[1], "my_hero") && same(list.items[2], "Pudge"));
    check(same(list.items[3], "Abaddon") && list.count > 100);
    lines_free(&list);
}

static void test_pictures(void) {
    check(mix(0x102030, 0xffffff, 0.0) == 0x102030 && mix(0x102030, 0xff00ff, 1.0) == 0xff00ff);
    check(windows_color(0x102030) == 0x302010);
    load_pictures();
    const Picture *all = (const Picture *)&app.pictures;
    for (int i = 0; i < (int)(sizeof app.pictures / sizeof(Picture)); i++) check(all[i].width > 0 && all[i].pixels);
}

// -------------------------------------------------------------------- sound, server, setup

static void test_sounds(void) {
    size_t size;
    unsigned char *wav = make_sound(800.0, 0.25, 2, 0.5, &size);
    const short *samples = (const short *)(wav + 44);
    int loudest = 0;
    for (int i = 0; i < 5000; i++) loudest = max(loudest, samples[i]);
    check(size == 44 + (11025 + 3528) * 2 * 2 && samples[0] == 0 && loudest > 16000 && loudest < 16400);
    free(wav);
    wav = make_sound(800.0, 0.25, 1, 0.0, &size);
    int noise = 0;
    for (size_t i = 44; i < size; i++) noise += wav[i];
    check(noise == 0);
    free(wav);
    check(loudness(100) == 1.0 && loudness(0) == 0.0 && fabs(loudness(20) - 0.1) < 0.001);
    check(part_of(33, 100) == 33 && part_of(80, 50) == 40 && part_of(1, 10) == 1 && part_of(50, 0) == 0);
    check(speech_rate(1.0) == 0 && speech_rate(3.0) == 10 && speech_rate(99.0) == 10 && speech_rate(0.5) == -6);
}

static void test_preview(void) {
    state.preview = 0;
    check(!is_stopped(0) && is_stopped(1));
    state.preview = 2; // the user clicked on another one
    check(!is_stopped(0) && is_stopped(1) && !is_stopped(2));
    state.muted = true;
    check(is_stopped(0) && is_stopped(2));
    state.muted = false;
    stop_preview();
    check(is_stopped(2));
}

static void test_voice_table(void) {
    Voices old = parse_options("id | voice\n2 | Zira | en-US\n5 | David");
    VoiceRows rows = {};
    push(&rows, (VoiceRow){0, "Hazel", "en-GB", "Female"});
    push(&rows, (VoiceRow){0, "David", "en-US", "Male"});
    push(&rows, (VoiceRow){0, "Zira", "", ""});
    char *table = make_table(&old, &rows);
    Voices new = parse_options(table);
    check(new.count == 3 && new.items[0].id == 2 && new.items[1].id == 5 && new.items[2].id == 6);
    check(same(new.items[2].name, "Hazel"));
    check(strstr(table, "6  | Hazel                         | en-GB    | Female\n"));
    char language[20];
    read_language("809;9", language, sizeof language);
    check(same(language, "en-GB"));
    free(table);
    drop(&old);
    drop(&new);
    drop(&rows);
}

static void test_requests(void) {
    check(body_size("POST / HTTP/1.1\r\nHost: a:1\r\ncontent-length: 12\r\n\r\n") == 12);
    check(body_size("GET / HTTP/1.1\r\n\r\n") == 0);
    check(body_size("Content-Length: 4000000000\r\n") > MAX_BODY);
}

static void test_prepare(void) {
    put("old/reminders/pudge.txt", "1");
    put("old/volume.txt", "30");
    set_text(root, in_folder("new"));
    check(prepare(in_folder("old")));
    check(has_text("new/volume.txt", "30") && saved_volume() == 30);
    check(has_text("new/reminders/default.txt", DEFAULT_REMINDERS));
    // the next start changes nothing
    put("new/reminders/pudge.txt", "2");
    put("old/reminders/axe.txt", "3");
    check(prepare(in_folder("old")));
    check(has_text("new/reminders/pudge.txt", "2") && changed(in_folder("new/reminders/axe.txt")) == -1);
}

static void test_default_file(void) {
    ReminderFile file = parse_file("", DEFAULT_REMINDERS);
    Rule rule;
    check(file.rows.count == 2 && count_disabled(&file) == 0);
    for (int i = 0; i < file.rows.count; i++) check(read_cells(file.rows.items[i].cells.at, &NO_VOICES, &rule));
    free_file(&file);
}

static void test_setup(void) {
    Lines libraries = read_libraries("\"0\"\n{\n\t\"path\"\t\t\"D:\\\\Steam Games\"\n\t\"label\"\t\"\"\n}");
    check(libraries.count == 1 && same(libraries.items[0], "D:/Steam Games"));
    lines_free(&libraries);

    char steam[PATH_SIZE], cfg[PATH_SIZE], found[PATH_SIZE], path[PATH_SIZE], text[PATH_SIZE + 20];
    set_text(steam, in_folder("steam"));
    set_text(cfg, in_folder("games/steamapps/common/dota 2 beta/game/dota/cfg"));
    snprintf(text, sizeof text, "\"path\"  \"%s\"\n", in_folder("games"));
    put("steam/steamapps/libraryfolders.vdf", text);
    check(!find_dota(steam, found, sizeof found) && !has_launch_option(steam));
    make_folder(cfg);
    check(find_dota(steam, found, sizeof found) && same(found, cfg));
    check(install_config(cfg, path, sizeof path) && ends_with(path, "/cfg/gamestate_integration/" CONFIG));
    check(has_text("games/steamapps/common/dota 2 beta/game/dota/cfg/gamestate_integration/" CONFIG, DOTA_CONFIG));
    put("steam/userdata/123/config/localconfig.vdf", "\"LaunchOptions\" \"-novid -gamestateintegration\"");
    check(has_launch_option(steam));
}

int main(void) {
    quiet = true;
    CO_MTA_USAGE_COOKIE cookie;
    CoIncrementMTAUsage(&cookie);
    char temp[PATH_SIZE - 100];
    read_variable(L"TEMP", temp, sizeof temp);
    replace_letter(temp, '\\', '/');
    snprintf(folder, sizeof folder, "%s/Dota2Reminder_tests_%lu", temp, GetCurrentProcessId());

    test_times();
    test_rules();
    test_side_and_volume();
    test_role();
    test_ended();
    test_other_lines();
    test_json();
    test_match();
    test_team();
    test_role_plays();
    test_counts_alone();
    test_pause();
    test_late();
    test_problems();
    test_reload();
    test_exact_clock();
    test_countdown();
    test_keeps_lines();
    test_new_columns();
    test_edits_rows();
    test_names();
    test_scrollbars();
    test_hero_list();
    test_pictures();
    test_sounds();
    test_preview();
    test_voice_table();
    test_requests();
    test_prepare();
    test_default_file();
    test_setup();

    delete_folder(folder);
    printf("%d checks, %d failed\n", checks, failed);
    return failed > 0;
}
