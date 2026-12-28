// Window of the app. Edits the files in the reminders folder, the engine loads them again itself.
//
// One window draws everything itself. Only text fields (`hero_edit`, `cell_edit`) and the open list (`list`) are
// controls of Windows. Windows can call `window_proc` again from inside of its functions: `app.busy` is true then and
// the message goes to Windows only. So message boxes open only after the work is done: set `app.question`,
// `end_work` opens the box and `use_answer` handles the answer.
#pragma once
#include "assets.c"
#include "draw.c"
#include "file.c"
#include "server.c"

static const char WINDOW_TITLE[] = "Dota 2 reminders";
constexpr UINT TICK = 250; // milliseconds. How often the window looks for something new to draw
enum { TICK_TIMER = 1, TIP_TIMER, ARROW_TIMER }; // ARROW_TIMER scrolls again while an arrow of a scrollbar is pressed
constexpr double GLOW_TIME = 4.0; // seconds that a rule glows after it played
constexpr double OTHERS = 0.7; // how much the rows of the other team and the other roles fade
constexpr double GLOW_STEPS = 16.0; // from full light to normal, one step per tick

constexpr int BANNER = 88;
constexpr int TOP = 146; // of the table
constexpr int HEADER = 37;
constexpr int BOTTOM = 58; // height below the table
constexpr int EDGE = 12; // space left and right
constexpr int ROW = 32;
constexpr int CHECK_WIDTH = 42;
constexpr int PLAY_WIDTH = 34; // column of the Play icons, after the first column
constexpr int ICONS_WIDTH = 74; // Duplicate and Delete beside the table
enum { DUPLICATE_ICON, DELETE_ICON, ROW_ICONS, PLAY_ICON = ROW_ICONS };
static const int ICON_X[ROW_ICONS] = {20, 54};
static const char *const ICON_NAMES[] = {"Duplicate", "Delete", "Play"};
constexpr int BAR = 12; // scrollbars
constexpr int ARROW = 17; // width of the arrow in fields with a list
constexpr int LIST_ROW = 22;
constexpr int VOLUME_WIDTH = 140;
static const RECT HERO_AREA = {58, 101, 265, 132};
static const RECT TEAM_AREA = {321, 101, 417, 132};
static const RECT ROLE_AREA = {475, 101, 608, 132};

constexpr int PLANETS_COUNT = 3; // hour, minute, second
constexpr int PLANET_STEPS = 4; // rows of planets.png: moved by 1/4 pixel right (4 times) and down
constexpr int PLANET_SIZE = 21;
static const double ORBITS[PLANETS_COUNT] = {13.5, 17.6, 21.5}; // distance of the planets from the middle
constexpr int MIDDLE_X = 50; // of the orrery in the banner
constexpr int MIDDLE_Y = 44;
constexpr int DIGIT_WIDTH = 48; // one digit with its light
constexpr int DIGIT_HEIGHT = 68;
constexpr int DIGIT_STEP = 24; // from one digit to the next, the light overlaps

/// Columns in the order of the window: number in `COLUMNS`, width, help while a cell is open.
static const int SHOWN[CELLS] = {TEXT_CELL, VOLUME, SIDE, ROLE, START, INTERVAL, END, COUNT, TTS, SPEED};
static const int WIDTHS[CELLS] = {232, 70, 92, 132, 68, 84, 74, 72, 236, 128};
static const char *const HELP[CELLS] = {
    "text to speak, or [beep] or [ping] for a sound",
    "percent of the volume at the top, 0 to 100%",
    "common, radiant or dire. Empty = common",
    "common, or one of the roles in the list. Empty = common",
    "first time, mm:ss, empty = 00:00",
    "play again after mm:ss, empty = once",
    "last time, mm:ss or inf",
    "times in a row, 1 to 20",
    "voice, empty = default TTS",
    "like x1.5 or x2, empty = x1",
};

typedef enum { RELOAD, MUTE, ADD, UNDO, REDO, SAVE, BUTTONS } Button;

/// Something under the mouse. Rows are numbers in `app.file.rows`.
typedef enum {
    HIT_NOTHING,
    HIT_HERO,
    HIT_TEAM,
    HIT_ROLE,
    HIT_VOICE,
    HIT_BUTTON, // item = Button
    HIT_VOLUME,
    HIT_CHECK_ALL,
    HIT_BORDER, // right side of a column in the header. item = column in `SHOWN`
    HIT_CHECK, // row
    HIT_CELL, // row, item = column in `SHOWN`, or -1
    HIT_ICON, // row, item = number in ICON_NAMES
    HIT_EDITOR_ARROW,
    HIT_SCROLL_DOWN, // scrollbars
    HIT_SCROLL_RIGHT,
    HIT_SCROLL_ARROW, // item = number in Layout.arrows
} HitKind;
typedef struct { HitKind kind; int item, row; } Hit;

/// What the pressed mouse button does. It started on this Hit, HIT_NOTHING = no button is pressed.
typedef struct {
    Hit hit;
    int from; // border: x of the mouse minus width. Row: y of the mouse. Scrollbars: place of the mouse on the bar
    bool moved; // the row
} Press;

/// Part of the window that gets the keys. Bigger numbers are buttons. The text fields have the focus of Windows.
enum { FOCUS_HERO, FOCUS_TEAM, FOCUS_ROLE, FOCUS_VOICE, FOCUS_TABLE, FOCUS_BUTTON };

typedef enum { LIST_CLOSED, LIST_HERO, LIST_TEAM, LIST_ROLE, LIST_VOICE, LIST_CELL } ListOf;

/// What to do after unsaved changes are saved or thrown away.
typedef struct {
    enum { STAY, GO_TO_HERO, CLOSE_WINDOW } kind;
    char hero[NAME_SIZE];
} Next;

typedef struct {
    enum { ASK_NOTHING, ASK_DELETE, ASK_UNSAVED, ASK_OVERWRITE, SHOW_ERROR } kind;
    char *text; // delete: the line of the file. Error: what is wrong
    int line; // to delete
    Next next;
} Question;

/// Row of the table: more about the row with the same number in `app.file.rows`.
typedef struct {
    char voice[VOICE_NAME + 30]; // with its id
    bool good; // false = disabled or bad, it has no rule
    bool ended;
    Rule rule;
} Row;

/// A rule that played at this time.
typedef struct { int line; double start; } Glow;

/// Places of the table for this window size.
typedef struct {
    RECT table;
    RECT body; // rows
    RECT icons;
    RECT down; // scrollbars, empty if not needed
    RECT right;
    RECT arrows[4]; // at the ends of the scrollbars: up, down, left, right
    int visible; // rows that fit
} Layout;

/// Older or newer versions of the lines of the file.
typedef struct { Lines *items; int count, room; } Versions;

static struct {
    HWND window, hero_edit, cell_edit, list;
    WNDPROC old_field, old_list; // functions of Windows for text fields and lists
    HBRUSH brush;
    bool busy; // the app works on a message
    int width, height;
    struct { Picture day, night, planets, digits, sun, moon, icons, checked, unchecked, mixed; } pictures;

    ReminderFile file;
    bool has_file; // false = the file can not be read
    char file_hero[NAME_SIZE]; // the table shows the file of this hero
    FileTime file_time; // and this file on disk
    char file_name[NAME_SIZE];
    bool changed; // true = not saved yet
    Lines saved; // lines of the file on disk
    Versions undo, redo;
    Voices voices;
    struct { Row *items; int count, room; } rows;
    int selected; // line number, or -1
    struct { Glow *items; int count, room; } glowing;
    int playing; // line number of the rule that plays because the user clicked on Play, or -1
    int widths[CELLS];
    int top; // first visible row
    int left; // pixels

    char chosen[NAME_SIZE]; // hero
    Side team; // of the player, RADIANT or DIRE
    const char *role; // of the player, one of ROLES
    int editor_line; // the open cell, -1 = none
    int editor_column;
    ListOf opened; // the open list
    RECT list_area;
    Lines items; // of the list
    Hit hover, tip;
    Press press;
    int drop; // the dragged row goes in front of this one, or -1
    int focus;
    char status[1000];
    Color status_ink;

    char clock[30];
    Day day;
    POINT planets[PLANETS_COUNT]; // in 1/4 pixels
    bool searching; // for voices
    Question question;
} app = {.selected = -1, .playing = -1, .editor_line = -1, .drop = -1, .focus = FOCUS_TABLE, .busy = true};

// -------------------------------------------------------------------- names

/// "Nature's Prophet" -> "natures_prophet", the file name
static void hero_id(const char *name, char *out, size_t size) {
    size_t used = 0;
    bool space = false;
    for (; *name && used + 2 < size; name++) {
        if (*name == '\'') continue;
        if (*name == '-' || is_space(*name)) {
            space = used > 0;
            continue;
        }
        if (space) out[used++] = '_';
        space = false;
        out[used++] = *name;
    }
    out[used] = 0;
    lower(out);
}

/// Default, then heroes with their own file, then all other heroes.
static Lines hero_list(void) {
    char path[PATH_SIZE + 20], id[NAME_SIZE];
    snprintf(path, sizeof path, "%s/reminders", root);
    Lines list = {}, heroes = lines_split(HEROES), files = list_folder(path);
    lines_add(&list, "Default");
    for (int i = 0; i < files.count; i++) {
        char *file = files.items[i];
        if (!ends_with(file, ".txt") || same(file, "default.txt")) continue;
        file[strlen(file) - 4] = 0;
        int place = 0;
        for (; place < heroes.count; place++) {
            hero_id(heroes.items[place], id, sizeof id);
            if (same(id, file)) break;
        }
        push(&list, place < heroes.count ? lines_take(&heroes, place) : copy_text(file));
    }
    for (int i = 0; i < heroes.count; i++) if (*trim(heroes.items[i])) lines_add(&list, trim(heroes.items[i]));
    lines_free(&heroes);
    lines_free(&files);
    return list;
}

/// Heroes with this part in their name, best ones first: "ma" finds Magnus before Anti-Mage. `part` has small letters.
static Lines search_names(const Lines *heroes, const char *part) {
    Lines found = {};
    for (int at_start = 1; at_start >= 0; at_start--) {
        for (int i = 0; i < heroes->count; i++) {
            char name[NAME_SIZE];
            set_text(name, heroes->items[i]);
            lower(name);
            const char *place = strstr(name, part);
            if (place && (place == name) == at_start) lines_add(&found, heroes->items[i]);
        }
    }
    return found;
}

/// "3 Microsoft Zira Desktop" -> "3". A name without id stays a name.
static void cut_voice_id(char *text) {
    size_t size = strspn(text, "0123456789");
    if (size > 0 && text[size] == ' ') text[size] = 0;
}

static void add_voice_names(Lines *list, const Voices *voices) {
    for (int i = 0; i < voices->count; i++) {
        char name[VOICE_NAME + 30];
        snprintf(name, sizeof name, "%lld %s", voices->items[i].id, voices->items[i].name);
        lines_add(list, name);
    }
}

/// "3" -> "3 Microsoft Zira Desktop". Empty or unknown stays the same.
static void voice_name(const char *text, const Voices *voices, char *out, size_t size) {
    for (int i = 0; i < voices->count; i++) {
        snprintf(out, size, "%lld", voices->items[i].id);
        if (!same(out, text)) continue;
        snprintf(out, size, "%s %s", text, voices->items[i].name);
        return;
    }
    snprintf(out, size, "%s", text);
}

static void clock_text(bool in_match, long long clock, char *out, size_t size) {
    if (!in_match) snprintf(out, size, "--:--");
    else snprintf(out, size, "%s%02lld:%02lld", clock < 0 ? "-" : "", llabs(clock) / 60, llabs(clock) % 60);
}

static bool is_down(int key) { return GetKeyState(key) < 0; }

/// Text of a field. Give it back with `free`.
static char *read_field(HWND field) {
    int size = GetWindowTextLengthW(field) + 1;
    wchar_t *words = make(size * sizeof(wchar_t));
    GetWindowTextW(field, words, size);
    char *text = narrow(words);
    free(words);
    return text;
}

static void write_field(HWND field, const char *text) {
    wchar_t *words = wide(text);
    SetWindowTextW(field, words);
    free(words);
}

static void select_all(HWND field) { SendMessageW(field, EM_SETSEL, 0, -1); }

static int clamp(int value, int low, int high) { return max(min(value, high), low); }

typedef struct { int start, size; } Span;

/// Bar of a scrollbar, if `shown` of `all` fit, and the first one is `first`.
static Span thumb(int length, int first, int shown, int all) {
    Span bar = {.size = clamp(length * shown / max(all, 1), min(24, length), length)};
    if (all > shown) bar.start = (length - bar.size) * min(first, all - shown) / (all - shown);
    return bar;
}

static bool same_hit(Hit a, Hit b) { return a.kind == b.kind && a.item == b.item && a.row == b.row; }

// -------------------------------------------------------------------- places

/// Radiant or Dire, as in the list and in last_team.txt.
static const char *team_name(Side team) { return team == DIRE ? "dire" : "radiant"; }

/// It gets smaller in a narrow window, so the volume bar has space.
static RECT voice_area(void) { return rect(732, 101, min(987, app.width - 321), 132); }

static RECT button_area(Button button) {
    int x = 0, y = app.height - 48;
    switch (button) {
        case RELOAD: x = voice_area().right + 6; y = 98; break;
        case MUTE: x = app.width - 56; y = 98; break;
        case ADD: x = 12; break;
        case UNDO: x = 68; break;
        case REDO: x = 118; break;
        case SAVE: x = 174; break;
        case BUTTONS: break;
    }
    return rect(x, y, x + 44, y + 38);
}

static RECT volume_area(void) { return rect(app.width - 257, 105, app.width - 257 + VOLUME_WIDTH, 129); }

static RECT status_area(void) { return rect(226, app.height - 48, app.width - 14, app.height - 10); }

/// Width of the first `count` columns.
static int columns_width(int count) {
    int sum = 0;
    for (int i = 0; i < count; i++) sum += app.widths[i];
    return sum;
}

static int table_width(void) { return CHECK_WIDTH + columns_width(CELLS) + PLAY_WIDTH; }

static Layout get_layout(void) {
    int down = 0, right = 0; // space for the scrollbars
    for (int i = 0; i < 2; i++) {
        // one bar takes space of the other one, so look twice
        int height = app.height - BOTTOM - TOP - HEADER - 2 - right;
        down = app.rows.count * ROW > height ? BAR + 4 : 0;
        int width = app.width - 2 * EDGE - ICONS_WIDTH - 4 - down;
        right = table_width() > width ? BAR + 4 : 0;
    }
    Layout l = {.table = rect(EDGE, TOP, app.width - EDGE - ICONS_WIDTH - down, app.height - BOTTOM - right)};
    l.body = rect(l.table.left + 2, l.table.top + HEADER, l.table.right - 2, l.table.bottom - 2);
    l.icons = rect(l.table.right, l.body.top, l.table.right + ICONS_WIDTH, l.table.bottom);
    l.visible = max((l.body.bottom - l.body.top) / ROW, 1);
    int x = app.width - EDGE - BAR, y = l.table.bottom + 4; // of the scrollbars
    int part = BAR + 2; // one arrow
    if (down > 0) {
        l.down = rect(x, l.body.top + part, x + BAR, l.body.bottom - part);
        l.arrows[0] = rect(x, l.body.top, x + BAR, l.body.top + BAR);
        l.arrows[1] = rect(x, l.body.bottom - BAR, x + BAR, l.body.bottom);
    }
    if (right > 0) {
        l.right = rect(l.table.left + part, y, l.table.right - part, y + BAR);
        l.arrows[2] = rect(l.table.left, y, l.table.left + BAR, y + BAR);
        l.arrows[3] = rect(l.table.right - BAR, y, l.table.right, y + BAR);
    }
    return l;
}

/// Left side of a column.
static int column_x(int column) {
    return EDGE + 2 + CHECK_WIDTH - app.left + columns_width(column) + (column > 0 ? PLAY_WIDTH : 0);
}

/// Top of a row. It can be above or below the visible part.
static int row_y(int row) { return TOP + HEADER + (row - app.top) * ROW; }

static bool is_editing(void) { return app.editor_line >= 0; }

/// Place of the open cell, empty if it is not visible.
static RECT editor_area(void) {
    int row = is_editing() ? find_line(&app.file, app.editor_line) : -1;
    if (row < 0) return rect(0, 0, 0, 0);
    int x = column_x(app.editor_column), y = row_y(row);
    return overlap(rect(x, y, x + app.widths[app.editor_column], y + ROW), get_layout().body);
}

/// Number in `COLUMNS` of the open cell, or -1.
static int editor_kind(void) { return is_editing() ? SHOWN[app.editor_column] : -1; }

/// The open cell has a list, or arrows for the count.
static bool has_arrow(void) {
    int kind = editor_kind();
    return kind == TEXT_CELL || kind == SIDE || kind == VOLUME || kind == ROLE || kind == END || kind == SPEED
        || kind == COUNT || kind == TTS;
}

static RECT thumb_down(const Layout *l) {
    Span bar = thumb(l->down.bottom - l->down.top, app.top, l->visible, app.rows.count);
    return rect(l->down.left, l->down.top + bar.start, l->down.right, l->down.top + bar.start + bar.size);
}

static RECT thumb_right(const Layout *l) {
    Span bar = thumb(l->right.right - l->right.left, app.left, l->body.right - l->body.left, table_width());
    return rect(l->right.left + bar.start, l->right.top, l->right.left + bar.start + bar.size, l->right.bottom);
}

static Hit find_hit(int x, int y) {
    Layout l = get_layout();
    if (has_arrow()) {
        RECT area = editor_area();
        if (contains(rect(area.right - ARROW, area.top, area.right, area.bottom), x, y)) return (Hit){HIT_EDITOR_ARROW};
    }
    for (int i = 0; i < BUTTONS; i++) if (contains(button_area(i), x, y)) return (Hit){HIT_BUTTON, i};
    if (contains(HERO_AREA, x, y)) return (Hit){HIT_HERO};
    if (contains(TEAM_AREA, x, y)) return (Hit){HIT_TEAM};
    if (contains(ROLE_AREA, x, y)) return (Hit){HIT_ROLE};
    if (contains(voice_area(), x, y)) return (Hit){HIT_VOICE};
    if (contains(volume_area(), x, y)) return (Hit){HIT_VOLUME};
    if (contains(l.down, x, y)) return (Hit){HIT_SCROLL_DOWN};
    if (contains(l.right, x, y)) return (Hit){HIT_SCROLL_RIGHT};
    for (int i = 0; i < 4; i++) if (contains(l.arrows[i], x, y)) return (Hit){HIT_SCROLL_ARROW, i};
    int row = app.top + max(y - l.body.top, 0) / ROW;
    if (contains(l.icons, x, y) && row < app.rows.count) {
        for (int i = 0; i < ROW_ICONS; i++) {
            if (abs(x - l.icons.left - ICON_X[i]) < 16) return (Hit){HIT_ICON, i, row};
        }
        return (Hit){HIT_NOTHING};
    }
    if (!contains(l.table, x, y)) return (Hit){HIT_NOTHING};
    if (y < l.body.top) {
        for (int i = 0; i < CELLS; i++) {
            if (abs(column_x(i) + app.widths[i] - x) <= 4) return (Hit){HIT_BORDER, i};
        }
        return (Hit){x < column_x(0) ? HIT_CHECK_ALL : HIT_NOTHING};
    }
    if (row >= app.rows.count) return (Hit){HIT_NOTHING};
    if (x < column_x(0)) return (Hit){HIT_CHECK, 0, row};
    if (x >= column_x(0) + app.widths[0] && x < column_x(1)) return (Hit){HIT_ICON, PLAY_ICON, row};
    for (int i = 0; i < CELLS; i++) if (x < column_x(i) + app.widths[i]) return (Hit){HIT_CELL, i, row};
    return (Hit){HIT_CELL, -1, row};
}

// -------------------------------------------------------------------- drawing

/// Windows will ask to paint this part.
static void redraw(RECT area) { InvalidateRect(app.window, &area, FALSE); }

static void redraw_all(void) { redraw(rect(0, 0, app.width, app.height)); }

/// Table with its icons and scrollbars.
static void redraw_table(void) { redraw(rect(0, TOP, app.width, app.height - BOTTOM)); }

static void redraw_row(int row) {
    int y = row_y(row);
    RECT area = overlap(rect(0, y, app.width, y + ROW), rect(0, TOP, app.width, app.height - BOTTOM));
    if (!is_empty(area)) redraw(area);
}

static void redraw_line(int line) {
    int row = find_line(&app.file, line);
    if (row >= 0) redraw_row(row);
}

static void redraw_hit(Hit hit) {
    if (hit.kind == HIT_BUTTON) redraw(button_area(hit.item));
    else if (hit.kind == HIT_ICON) redraw_row(hit.row);
    else if (hit.kind == HIT_SCROLL_DOWN) redraw(get_layout().down);
    else if (hit.kind == HIT_SCROLL_RIGHT) redraw(get_layout().right);
    else if (hit.kind == HIT_SCROLL_ARROW) redraw(get_layout().arrows[hit.item]);
}

/// Orrery, hero, game clock in glowing digits, and sun or moon beside it. No match = night.
static void draw_banner(void) {
    bool day = app.day == DAY;
    fill(rect(0, 0, app.width, BANNER), BACK);
    draw_picture(day ? &app.pictures.day : &app.pictures.night, 0, 0);
    for (int i = 0; i < PLANETS_COUNT; i++) {
        // the planets are never left of the window or above it
        int x = app.planets[i].x, y = app.planets[i].y;
        int left = i * PLANET_SIZE, top = (x % PLANET_STEPS * PLANET_STEPS + y % PLANET_STEPS) * PLANET_SIZE;
        draw_part(&app.pictures.planets, rect(left, top, left + PLANET_SIZE, top + PLANET_SIZE),
            x / PLANET_STEPS - PLANET_SIZE / 2, y / PLANET_STEPS - PLANET_SIZE / 2);
    }
    Color title = day ? DAY_TITLE : GOLD;
    char uses[NAME_SIZE + 10];
    snprintf(uses, sizeof uses, "uses %s", app.file_name);
    draw_text(app.chosen, rect(104, 14, app.width - 250, 54), FONT_TITLE, title, DT_LEFT);
    draw_text(uses, rect(105, 53, app.width - 250, 74), FONT_TEXT, day ? INK : DIM, DT_LEFT);

    int right = app.width - 24;
    const char *caption = same(app.clock, "--:--") ? "WAITING FOR MATCH" : "GAME TIME";
    draw_text(caption, rect(right - 200, 8, right, 28), FONT_CAPTION, title, DT_RIGHT);
    int size = (int)strlen(app.clock);
    for (int row = 0; row < 2; row++) {
        // light of all digits is behind the digits
        for (int i = 0; i < size; i++) {
            char letter = app.clock[size - 1 - i];
            int column = letter == ':' ? 10 : letter == '-' ? 11 : letter - '0';
            int left = column * DIGIT_WIDTH;
            draw_part(&app.pictures.digits,
                rect(left, row * DIGIT_HEIGHT, left + DIGIT_WIDTH, (row + 1) * DIGIT_HEIGHT),
                right - DIGIT_STEP * i - (DIGIT_STEP + DIGIT_WIDTH) / 2, 51 - DIGIT_HEIGHT / 2);
        }
    }
    if (app.day == DAY_UNKNOWN) return;
    const Picture *light = day ? &app.pictures.sun : &app.pictures.moon;
    draw_picture(light, right - size * DIGIT_STEP - 30 - light->width / 2, 51 - light->height / 2);
}

/// Field with an arrow for its list.
static void draw_field(RECT area, const char *text, bool focused) {
    fill(area, PANEL);
    fill(rect(area.right - ARROW, area.top, area.right, area.bottom), STRIPE);
    fill(rect(area.right - ARROW, area.top, area.right - ARROW + 1, area.bottom), LINE);
    draw_arrow(area.right - ARROW / 2 - 1, (area.top + area.bottom) / 2 - 1, false, GOLD);
    draw_frame(area, focused ? TEAL : LINE);
    draw_text(text, rect(area.left + 6, area.top, area.right - ARROW - 2, area.bottom), FONT_TEXT, INK, DT_LEFT);
}

/// One icon with its middle at this place.
static void draw_icon(int column, int row, int x, int y) {
    draw_part(&app.pictures.icons, rect(column * 20, row * 20, column * 20 + 20, row * 20 + 20), x - 10, y - 10);
}

static bool is_enabled(Button button) {
    switch (button) {
        case RELOAD: return !app.searching;
        case UNDO: return app.undo.count > 0;
        case REDO: return app.redo.count > 0;
        case SAVE: return app.changed;
        default: return true;
    }
}

static void draw_button(Button button, bool muted, bool focused) {
    static const int ICON[BUTTONS] = {[RELOAD] = 8, [MUTE] = 6, [ADD] = 0, [UNDO] = 3, [REDO] = 4, [SAVE] = 5};
    RECT area = button_area(button);
    bool hover = same_hit(app.hover, (Hit){HIT_BUTTON, button});
    Color back = hover ? HOVER : STRIPE, border = LINE;
    int icon = ICON[button], icon_row = 0;
    if (!is_enabled(button)) {
        back = BACK;
        border = STRIPE;
        icon_row = 1;
    } else if (button == SAVE) {
        back = hover ? GOLD_HOVER : GOLD;
        border = GOLD;
        icon_row = 2;
    } else if (button == MUTE && muted) {
        back = hover ? MUTED_HOVER : MUTED;
        border = RED;
        icon = 7;
    }
    fill(area, back);
    draw_frame(area, focused ? TEAL : border);
    draw_icon(icon, icon_row, area.left + 22, area.top + 19);
}

/// Everything above and below the table.
static void draw_bars(void) {
    HWND focus = GetFocus();
    bool in_window = focus == app.window;
    char voice[VOICE_NAME], text[VOICE_NAME + 30];
    file_voice(&app.file, voice, sizeof voice);
    voice_name(voice, &app.voices, text, sizeof text);
    draw_text("Hero", rect(14, 101, 58, 132), FONT_TEXT, INK, DT_LEFT);
    draw_field(HERO_AREA, "", focus == app.hero_edit);
    draw_text("Side", rect(283, 101, 321, 132), FONT_TEXT, INK, DT_LEFT);
    draw_field(TEAM_AREA, team_name(app.team), in_window && app.focus == FOCUS_TEAM);
    draw_text("Role", rect(435, 101, 475, 132), FONT_TEXT, INK, DT_LEFT);
    draw_field(ROLE_AREA, app.role, in_window && app.focus == FOCUS_ROLE);
    draw_text("Default TTS", rect(626, 101, 730, 132), FONT_TEXT, INK, DT_LEFT);
    draw_field(voice_area(), text, in_window && app.focus == FOCUS_VOICE);

    RECT area = volume_area();
    int volume = get_volume();
    double start = area.left + 8.0, end = area.right - 8.0, x = start + (end - start) * volume / 100.0;
    draw_round_line(start, end, 117.0, 3.0, LINE);
    draw_round_line(start, x, 117.0, 3.0, GOLD);
    draw_round_line(x, x, 117.0, 6.0, BACK);
    draw_round_line(x, x, 117.0, 5.0, INK);
    snprintf(text, sizeof text, "%d%%", volume);
    draw_text(text, rect(area.right, 98, app.width - 68, 136), FONT_TEXT, DIM, DT_RIGHT);

    bool muted = is_muted();
    for (int i = 0; i < BUTTONS; i++) draw_button(i, muted, in_window && app.focus == FOCUS_BUTTON + i);
    if (!*app.status && muted) draw_text("MUTED", status_area(), FONT_TEXT, RED, DT_RIGHT);
    else draw_text(app.status, status_area(), FONT_TEXT, app.status_ink, DT_RIGHT);
}

/// The rule is for the other team or another role. This does not change its checkbox, and it can still be edited.
static bool is_for_others(int number) {
    const FileRow *row = &app.file.rows.items[number];
    if (!app.rows.items[number].good && !row->disabled) return false; // bad rows stay red
    Side side;
    if (read_side(row->cells.at[SIDE], &side) && side != COMMON && side != app.team) return true;
    const char *role = read_role(row->cells.at[ROLE]);
    return role && *role && !same(role, app.role);
}

/// What the table shows in a cell.
static const char *cell_text(int number, int kind) {
    if (kind == TTS) return app.rows.items[number].voice;
    const char *text = app.file.rows.items[number].cells.at[kind];
    if (*text) return text;
    return kind == SIDE || kind == ROLE ? "common" : kind == VOLUME ? "100%" : "";
}

/// Background and text color of a row.
static void row_colors(int number, Color *back, Color *ink) {
    const FileRow *row = &app.file.rows.items[number];
    const Row *more = &app.rows.items[number];
    bool selected = app.selected == row->line, dim = row->disabled || more->ended;
    for (int i = 0; i < app.glowing.count; i++) {
        const Glow *glow = &app.glowing.items[i];
        if (glow->line != row->line) continue;
        // rules that just played shine gold and fade out
        double part = round((1.0 - (now() - glow->start) / GLOW_TIME) * GLOW_STEPS) / GLOW_STEPS;
        if (part <= 0.0) continue;
        *back = mix(selected ? SELECTED : PANEL, GOLD, part);
        *ink = mix(selected ? WHITE : INK, BACK, fmin(part * 1.6, 1.0));
        return;
    }
    if (is_for_others(number)) { // the whole row fades
        *back = selected ? SELECTED : BACK;
        *ink = selected ? WHITE : INK;
        return;
    }
    *back = selected ? SELECTED : number % 2 == 1 ? STRIPE : PANEL;
    if (selected) *ink = dim ? SELECTED_DIM : WHITE;
    else *ink = dim ? FAINT : more->good ? INK : RED;
}

static void draw_row(int number, const Layout *l, RECT clip) {
    const FileRow *row = &app.file.rows.items[number];
    RECT body = l->body, icons = l->icons;
    int y = row_y(number);
    if (is_empty(overlap(clip, rect(0, y, app.width, y + ROW)))) return;
    Color back, ink;
    row_colors(number, &back, &ink);
    set_clip(overlap(clip, body));
    fill(rect(body.left, y, body.right, y + ROW), back);
    draw_picture(row->disabled ? &app.pictures.unchecked : &app.pictures.checked, EDGE + 18 - app.left, y + 7);
    for (int i = 0; i < CELLS; i++) {
        int x = column_x(i);
        draw_text(cell_text(number, SHOWN[i]), rect(x + 4, y, x + app.widths[i] - 4, y + ROW), FONT_TEXT, ink, DT_LEFT);
    }
    bool plays = app.playing == row->line, other = is_for_others(number);
    if (!plays) draw_icon(9, 0, column_x(1) - PLAY_WIDTH / 2, y + ROW / 2);
    if (other) fade(rect(body.left, y, body.right, y + ROW), back, OTHERS);
    if (plays) draw_icon(10, 3, column_x(1) - PLAY_WIDTH / 2, y + ROW / 2);
    set_clip(overlap(clip, icons));
    fill(rect(icons.left, y, icons.right, y + ROW), back);
    bool red = same_hit(app.hover, (Hit){HIT_ICON, DELETE_ICON, number});
    draw_icon(1, 0, icons.left + ICON_X[DUPLICATE_ICON], y + ROW / 2);
    if (!red) draw_icon(2, 0, icons.left + ICON_X[DELETE_ICON], y + ROW / 2);
    if (other) fade(rect(icons.left, y, icons.right, y + ROW), back, OTHERS);
    if (red) draw_icon(2, 3, icons.left + ICON_X[DELETE_ICON], y + ROW / 2);
}

/// Border and arrows of the open cell.
static void draw_editor(void) {
    RECT area = editor_area();
    if (is_empty(area)) return;
    if (has_arrow()) {
        draw_field(area, "", true);
    } else {
        fill(area, PANEL);
        draw_frame(area, TEAL);
    }
    if (editor_kind() == COUNT) {
        int x = area.right - ARROW / 2 - 1;
        fill(rect(area.right - ARROW + 1, area.top + 1, area.right - 1, area.bottom - 1), STRIPE);
        draw_arrow(x, area.top + 7, true, GOLD);
        draw_arrow(x, area.bottom - 11, false, GOLD);
    }
}

static void draw_scrollbars(const Layout *l) {
    HitKind hover = app.hover.kind, press = app.press.hit.kind;
    if (!is_empty(l->down)) {
        fill(thumb_down(l), hover == HIT_SCROLL_DOWN || press == HIT_SCROLL_DOWN ? SELECTED : LINE);
    }
    if (!is_empty(l->right)) {
        fill(thumb_right(l), hover == HIT_SCROLL_RIGHT || press == HIT_SCROLL_RIGHT ? SELECTED : LINE);
    }
    for (int i = 0; i < 4; i++) {
        RECT area = l->arrows[i];
        if (is_empty(area)) continue;
        Hit arrow = {HIT_SCROLL_ARROW, i};
        fill(area, same_hit(app.hover, arrow) || same_hit(app.press.hit, arrow) ? SELECTED : LINE);
        int x = area.left + BAR / 2, y = area.top + BAR / 2;
        if (i < 2) draw_arrow(x, y - 2, i == 0, GOLD);
        else draw_side_arrow(x - 2, y, i == 2, GOLD);
    }
}

static void draw_table(RECT clip) {
    Layout l = get_layout();
    RECT table = l.table, body = l.body, icons = l.icons;
    if (!is_shown(rect(0, table.top, app.width, app.height - BOTTOM))) return;
    fill(table, PANEL);
    fill(icons, PANEL);
    fill(rect(table.left, table.top, table.right, body.top), BACK);

    set_clip(overlap(clip, rect(body.left, table.top, body.right, body.bottom)));
    int off = 0;
    for (int i = 0; i < app.file.rows.count; i++) off += app.file.rows.items[i].disabled;
    const Picture *box = off == 0 ? &app.pictures.checked
        : off == app.file.rows.count ? &app.pictures.unchecked : &app.pictures.mixed;
    draw_picture(box, EDGE + 18 - app.left, table.top + 10);
    for (int i = 0; i < CELLS; i++) {
        int x = column_x(i), right = x + app.widths[i];
        fill(rect(x - 1, table.top, x, body.top), LINE);
        fill(rect(right - 1, table.top, right, body.top), LINE);
        draw_text(COLUMNS[SHOWN[i]], rect(x + 8, table.top + 1, right - 4, body.top - 1), FONT_HEADING, GOLD, DT_LEFT);
    }
    fill(rect(body.left, body.top - 1, body.right, body.top), LINE);

    int last = min(app.top + l.visible + 1, app.rows.count);
    for (int number = app.top; number < last; number++) draw_row(number, &l, clip);
    set_clip(overlap(clip, body));
    if (app.drop >= 0) {
        int y = row_y(app.drop);
        fill(rect(body.left, y - 1, body.right, y + 1), GOLD);
    }
    draw_editor();
    set_clip(clip);
    fill(rect(icons.left, body.top - 1, icons.right, body.top), LINE);
    draw_frame(table, LINE);
    draw_scrollbars(&l);
    if (app.opened) draw_frame(with_border(app.list_area), TEAL);
}

/// Name of the button under the mouse, because the buttons show only icons. Return its place, empty = no tip.
static RECT tip_box(const char **text) {
    static const char *const NAMES[BUTTONS] = {
        [RELOAD] = "Reload voices", [MUTE] = "Mute", [ADD] = "Add", [UNDO] = "Undo (Ctrl+Z)", [REDO] = "Redo (Ctrl+Y)",
        [SAVE] = "Save and apply",
    };
    RECT area;
    if (app.tip.kind == HIT_VOLUME) {
        area = volume_area();
        *text = "Volume";
    } else if (app.tip.kind == HIT_BUTTON) {
        area = button_area(app.tip.item);
        *text = app.tip.item == MUTE && is_muted() ? "Unmute" : NAMES[app.tip.item];
    } else {
        return rect(0, 0, 0, 0);
    }
    int width = (int)strlen(*text) * 8 + 18;
    int x = min(area.left, app.width - width);
    int y = area.bottom + 30 < app.height ? area.bottom + 4 : area.top - 28;
    return rect(x, y, x + width, y + 24);
}

static void draw_tip(void) {
    const char *text;
    RECT area = tip_box(&text);
    if (is_empty(area)) return;
    fill(area, PANEL);
    draw_frame(area, GOLD);
    draw_text(text, rect(area.left + 8, area.top, area.right, area.bottom), FONT_TIP, INK, DT_LEFT);
}

static void show_tip(Hit tip) {
    const char *text;
    RECT area = tip_box(&text);
    if (!is_empty(area)) redraw(area);
    app.tip = tip;
    area = tip_box(&text);
    if (!is_empty(area)) redraw(area);
}

/// Windows wants a part of the window.
static void paint(void) {
    PAINTSTRUCT info;
    HDC dc = BeginPaint(app.window, &info);
    RECT area = info.rcPaint;
    set_clip(area);
    if (area.top < BANNER) draw_banner();
    if (area.bottom > BANNER) {
        fill(rect(0, BANNER, app.width, app.height), BACK);
        draw_bars();
        draw_table(area);
        draw_tip();
    }
    BitBlt(dc, area.left, area.top, area.right - area.left, area.bottom - area.top, canvas.dc, area.left, area.top,
        SRCCOPY);
    EndPaint(app.window, &info);
}

/// Help is DIM, problems are RED. Without text it shows if the app is muted.
static void show_status(Color ink, const char *format, ...) {
    va_list values;
    va_start(values, format);
    vsnprintf(app.status, sizeof app.status, format, values);
    va_end(values);
    app.status_ink = ink;
    redraw(status_area());
}

// -------------------------------------------------------------------- focus, scrolling, open cell and list

/// Keep the open field over its cell, also after scrolling.
static void place_editor(void) {
    if (!is_editing()) return;
    RECT area = editor_area();
    int width = area.right - area.left - 8 - (has_arrow() ? ARROW : 0);
    bool hidden = is_empty(area) || width < 1 || area.bottom - area.top < ROW;
    // not hidden for Windows, it would lose the focus
    MoveWindow(app.cell_edit, area.left + 5, hidden ? -100 : area.top + 6, max(width, 1), 19, TRUE);
}

static void scroll(int wanted_top, int wanted_left) {
    Layout l = get_layout();
    int top = clamp(wanted_top, 0, max(app.rows.count - l.visible, 0));
    int left = clamp(wanted_left, 0, max(table_width() - (l.body.right - l.body.left), 0));
    if (top != app.top || left != app.left) {
        app.top = top;
        app.left = left;
        redraw_table();
    }
    place_editor();
}

static void close_list(void) {
    if (!app.opened) return;
    app.opened = LIST_CLOSED;
    ShowWindow(app.list, SW_HIDE);
    redraw(with_border(app.list_area));
}

/// Hide the search and show the chosen hero again.
static void close_hero(void) {
    if (app.opened == LIST_HERO) close_list();
    char *text = read_field(app.hero_edit);
    if (!same(text, app.chosen)) write_field(app.hero_edit, app.chosen);
    free(text);
    redraw(HERO_AREA);
}

static void focus_on(int focus) {
    app.focus = focus;
    SetFocus(focus == FOCUS_HERO ? app.hero_edit : app.window);
    if (focus == FOCUS_HERO) select_all(app.hero_edit);
    else close_hero();
    redraw(rect(0, BANNER, app.width, TOP));
    redraw(rect(0, app.height - BOTTOM, app.width, app.height));
}

static void close_editor(void) {
    if (!is_editing()) return;
    int line = app.editor_line;
    app.editor_line = -1;
    close_list();
    ShowWindow(app.cell_edit, SW_HIDE);
    focus_on(FOCUS_TABLE);
    show_status(RED, "");
    redraw_line(line);
}

static void select_line(int line) {
    redraw_line(app.selected);
    redraw_line(line);
    app.selected = line;
}

/// Number of the selected row, or -1.
static int selected_row(void) { return find_line(&app.file, app.selected); }

/// Scroll until this line is visible.
static void show_line(int line) {
    int row = find_line(&app.file, line);
    if (row >= 0) scroll(clamp(app.top, max(row + 1 - get_layout().visible, 0), row), app.left);
}

/// Open one cell of the selected row. Enter = ready, Tab = next cell, Escape = cancel.
static void open_cell(int column) {
    int row = selected_row();
    if (row < 0) return;
    close_editor();
    int kind = SHOWN[column];
    show_line(app.selected);
    // scroll until the column is visible, its left side is more important
    RECT body = get_layout().body;
    int x = column_x(column), hidden = max(x + app.widths[column] - body.right, 0);
    scroll(app.top, app.left + min(hidden, x - body.left));

    const char *text = cell_text(row, kind);
    write_field(app.cell_edit, !*text && kind == COUNT ? "1" : text);
    app.editor_line = app.selected;
    app.editor_column = column;
    place_editor();
    ShowWindow(app.cell_edit, SW_SHOW);
    SetFocus(app.cell_edit);
    select_all(app.cell_edit);
    show_status(DIM, "%s", HELP[column]);
    redraw_row(row);
}

// -------------------------------------------------------------------- play one rule

static const char *icon_name(int row, int icon) {
    bool plays = icon == PLAY_ICON && row < app.file.rows.count && app.file.rows.items[row].line == app.playing;
    return plays ? "Stop" : ICON_NAMES[icon];
}

/// Stop instead of Play on the icon of this line, -1 = none.
static void show_playing(int line) {
    if (line == app.playing) return;
    if (app.playing >= 0) redraw_line(app.playing);
    if (line >= 0) redraw_line(line);
    app.playing = line;
    if (app.hover.kind == HIT_ICON && app.hover.item == PLAY_ICON && !is_editing()) {
        show_status(DIM, "%s", icon_name(app.hover.row, PLAY_ICON));
    }
}

static void stop_playing(void) {
    stop_preview();
    show_playing(-1);
}

/// Read this text now, once, also if the rule is off or not saved. If it plays already: stop it.
static void play_row(int number) {
    const FileRow *row = &app.file.rows.items[number];
    bool stop = app.playing == row->line;
    stop_playing();
    if (stop) return;
    Rule rule;
    if (is_muted()) {
        show_status(RED, "MUTED");
    } else if (!read_cells(row->cells.at, &app.voices, &rule)) {
        show_status(RED, "Can not play this rule");
    } else {
        Play play = {.sound = rule.sound, .speed = rule.speed, .count = 1, .volume = rule.volume};
        set_text(play.text, rule.text);
        char id[VOICE_NAME];
        file_voice(&app.file, id, sizeof id);
        const char *voice = *rule.voice ? rule.voice : read_voice(id, &app.voices);
        set_text(play.voice, voice ? voice : "");
        start_preview(play);
        show_playing(row->line);
    }
}

// -------------------------------------------------------------------- file and table

/// Fill the table.
static void show_file(void) {
    close_editor();
    close_list();
    app.changed = app.has_file && !lines_same(&app.file.lines, &app.saved);
    char text[NAME_SIZE];
    snprintf(text, sizeof text, "%s%s", WINDOW_TITLE, app.changed ? " - not saved" : "");
    write_field(app.window, text);
    hero_id(app.chosen, text, sizeof text);
    FileTime file = find_file(text);
    set_text(app.file_name, file_name(file.path));
    drop(&app.voices);
    app.voices = read_options();
    lock();
    bool in_match = state.engine.in_match;
    long long clock = state.engine.clock;
    unlock();
    drop(&app.rows);
    for (int i = 0; i < app.file.rows.count; i++) {
        const FileRow *source = &app.file.rows.items[i];
        Row row = {};
        voice_name(source->cells.at[TTS], &app.voices, row.voice, sizeof row.voice);
        row.good = !source->disabled && read_rule(app.file.lines.items[source->line], &app.voices, &row.rule);
        row.ended = row.good && is_ended(&row.rule, in_match, clock);
        push(&app.rows, row);
    }
    int kept = 0;
    for (int i = 0; i < app.glowing.count; i++) {
        if (find_line(&app.file, app.glowing.items[i].line) >= 0) app.glowing.items[kept++] = app.glowing.items[i];
    }
    app.glowing.count = kept;
    if (selected_row() < 0) app.selected = -1;
    scroll(app.top, app.left);
    redraw_all();
}

static void free_versions(Versions *versions) {
    for (int i = 0; i < versions->count; i++) lines_free(&versions->items[i]);
    drop(versions);
}

/// The file on disk of the chosen hero.
static FileTime chosen_file(void) {
    char id[NAME_SIZE];
    hero_id(app.chosen, id, sizeof id);
    return find_file(id);
}

/// Read the file, only if it is new or changed.
static void load_file(void) {
    char hero[NAME_SIZE], path[PATH_SIZE];
    hero_id(app.chosen, hero, sizeof hero);
    FileTime file = find_file(hero);
    if (same(app.file_hero, hero) && same_file(&app.file_time, &file)) return;
    stop_playing();
    snprintf(path, sizeof path, "%s/reminders/%s.txt", root, hero);
    char *text = read_file(file.path);
    app.has_file = text != NULL;
    if (text) show_status(RED, "");
    else show_status(RED, "Can not read %s: %s", file_name(file.path), last_error());
    free_file(&app.file);
    app.file = parse_file(path, text ? text : "");
    free(text);
    set_text(app.file_hero, hero);
    app.file_time = file; // also after an error: try again when the file changes
    lines_free(&app.saved);
    app.saved = lines_copy(&app.file.lines);
    free_versions(&app.undo);
    free_versions(&app.redo);
    drop(&app.glowing); // other lines now
    show_file();
}

/// Call it before a change of `app.file`, and `show_file` after it. This changes the table only, the file changes with
/// Save and apply. Return false if there is nothing to change.
static bool start_change(void) {
    if (!app.has_file) return false;
    stop_playing(); // the line numbers change
    push(&app.undo, lines_copy(&app.file.lines));
    free_versions(&app.redo);
    return true;
}

/// Undo or redo.
static void go_back(bool redo) {
    if (is_editing()) { // Ctrl+Z in an open cell only closes it
        close_editor();
        return;
    }
    Versions *from = redo ? &app.redo : &app.undo, *to = redo ? &app.undo : &app.redo;
    if (!from->count) return;
    stop_playing();
    push(to, app.file.lines);
    app.file.lines = from->items[--from->count];
    read_rows(&app.file);
    show_file();
}

/// New empty rule below the selected one, or at the end.
static void add_rule(void) {
    if (!start_change()) return;
    int place = app.selected >= 0 ? app.selected + 1 : file_end(&app.file);
    add_row(&app.file, place);
    show_file();
    select_line(place);
    open_cell(0);
}

static void toggle_rule(void) {
    int row = selected_row();
    if (row < 0) return;
    if (!*app.file.rows.items[row].cells.at[TEXT_CELL]) {
        open_cell(0); // needs a text first
    } else if (start_change()) {
        toggle_row(&app.file, app.selected);
        show_file();
    }
}

static void duplicate_rule(void) {
    if (app.selected < 0 || !start_change()) return;
    duplicate_row(&app.file, app.selected);
    show_file();
    select_line(app.selected + 1); // ready to edit the copy
    show_line(app.selected);
}

/// Ask first.
static void delete_rule(void) {
    if (app.selected < 0 || !app.has_file) return;
    app.question = (Question){.kind = ASK_DELETE, .line = app.selected,
        .text = copy_text(app.file.lines.items[app.selected])};
}

/// Put the text of the open field in the table. Return false if it is wrong.
static bool finish_edit(void) {
    if (!is_editing()) return true;
    int kind = editor_kind(), line = app.editor_line;
    char *field = read_field(app.cell_edit), *text = trim(field);
    if (kind == TTS) cut_voice_id(text);
    if (kind == COUNT && same(text, "1")) *text = 0; // empty = 1
    if (kind == SIDE || kind == ROLE) {
        lower(text);
        if (same(text, "common")) *text = 0;
    }
    char percent[20];
    if (kind == VOLUME && strlen(text) < sizeof percent - 1) {
        set_text(percent, text);
        clean_percent(percent);
        text = percent;
    }
    char *cells[CELLS] = {"text", "", "", "", "", "", "", "", "", ""};
    if (*text) cells[kind] = text;
    Rule rule;
    bool good = !strchr(text, '|') && !strstr(text, "/*") && !starts_with(text, "//")
        && read_cells(cells, &app.voices, &rule);
    int place = find_line(&app.file, line);
    if (!good) {
        show_status(RED, "Wrong %s: %s", COLUMNS[kind], HELP[app.editor_column]);
    } else if (place >= 0) {
        if (same(app.file.rows.items[place].cells.at[kind], text)) {
            close_editor();
        } else if (start_change()) {
            edit_cell(&app.file, line, kind, text);
            show_file();
        }
    }
    free(field);
    return good;
}

static void next_cell(bool back) {
    if (!is_editing()) return;
    int column = app.editor_column + (back ? -1 : 1);
    if (finish_edit() && column >= 0 && column < CELLS) open_cell(column);
}

/// Up and down for the count.
static void step_count(int step) {
    char *text = read_field(app.cell_edit), number[20];
    long long count = 1;
    read_number(trim(text), &count);
    snprintf(number, sizeof number, "%d", clamp((int)min(count, 21) + step, 1, 20));
    write_field(app.cell_edit, number);
    select_all(app.cell_edit);
    free(text);
}

// -------------------------------------------------------------------- saving

static void go_on(const Next *next) {
    if (next->kind == CLOSE_WINDOW) DestroyWindow(app.window);
    if (next->kind != GO_TO_HERO) return;
    char id[NAME_SIZE], path[PATH_SIZE + 20];
    hero_id(next->hero, id, sizeof id);
    lock();
    set_text(state.engine.hero, id); // the engine uses this hero at once
    unlock();
    snprintf(path, sizeof path, "%s/last_hero.txt", root);
    if (!write_file(path, next->hero)) print("Hero ERROR: %s\n", last_error());
    set_text(app.chosen, next->hero);
    app.selected = -1;
    app.top = app.left = 0;
    close_editor();
    close_hero();
    load_file();
}

/// Ask about unsaved changes, then go on.
static void leave(const Next *next) {
    if (app.changed) app.question = (Question){.kind = ASK_UNSAVED, .next = *next};
    else go_on(next);
}

static void write_changes(const Next *next) {
    if (!app.has_file) return;
    if (!save_file(&app.file)) {
        app.question = (Question){.kind = SHOW_ERROR, .text = copy_text(last_error())};
        return;
    }
    lines_free(&app.saved);
    app.saved = lines_copy(&app.file.lines);
    app.file_time = chosen_file();
    show_file();
    go_on(next);
}

/// Write the file. The engine loads it with the next Dota data.
static void save_changes(const Next *next) {
    FileTime file = chosen_file();
    if (!app.changed) go_on(next);
    else if (same_file(&app.file_time, &file)) write_changes(next);
    else app.question = (Question){.kind = ASK_OVERWRITE, .next = *next}; // changed in another program
}

/// Open the message box of a question. Return the answer.
static int show_question(const Question *q) {
    switch (q->kind) {
        case ASK_DELETE: {
            char *copy = copy_text(q->text), *line = trim(copy), text[RULE_TEXT + 40];
            while (starts_with(line, "//")) line += 2;
            Cells cells = split_row(line);
            const char *name = cells.at[TEXT_CELL];
            snprintf(text, sizeof text, "Delete this rule?\n\n%s", *name ? name : "(empty)");
            free(cells.buffer);
            free(copy);
            return show_box(app.window, text, "Delete rule", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
        }
        case ASK_UNSAVED:
            return show_box(app.window, "Save changes?", "Not saved", MB_YESNOCANCEL | MB_ICONQUESTION);
        case ASK_OVERWRITE:
            return show_box(app.window, "This file was changed in another program. Overwrite it?", "File changed",
                MB_YESNO | MB_ICONQUESTION);
        case SHOW_ERROR:
            return show_box(app.window, q->text, "Not saved", MB_ICONERROR);
        default:
            return 0;
    }
}

/// The user closed the message box of this question.
static void use_answer(const Question *q, int answer) {
    bool yes = answer == IDYES;
    if (q->kind == ASK_DELETE) {
        // the file can change on disk while the box is open
        if (yes && find_line(&app.file, q->line) >= 0 && same(app.file.lines.items[q->line], q->text)
            && start_change()) {
            delete_row(&app.file, q->line);
            show_file();
        }
    } else if (q->kind == ASK_UNSAVED) {
        if (yes) save_changes(&q->next);
        else if (answer == IDNO) go_on(&q->next);
    } else if (q->kind == ASK_OVERWRITE && yes) {
        write_changes(&q->next);
    }
}

// -------------------------------------------------------------------- lists

/// Open a list below its field, or above if there is more space. Takes over `items`.
static void open_list(ListOf owner, Lines items, const char *marked, int most) {
    close_list();
    lines_free(&app.items);
    app.items = items;
    RECT field = owner == LIST_HERO ? HERO_AREA : owner == LIST_TEAM ? TEAM_AREA : owner == LIST_ROLE ? ROLE_AREA
        : owner == LIST_VOICE ? voice_area() : editor_area();
    int above = field.top - 4, below = app.height - 4 - field.bottom;
    int wanted = min(items.count, most) * LIST_ROW;
    bool up = wanted > below && above > below;
    int height = min(wanted, (up ? above : below) / LIST_ROW * LIST_ROW);
    if (height <= 0) return;
    int y = up ? field.top - 1 - height : field.bottom + 1;
    int least = owner == LIST_VOICE ? 255 : 120; // width
    RECT area = rect(field.left + 1, y, max(field.right, field.left + least) - 1, y + height);
    SendMessageW(app.list, WM_SETREDRAW, FALSE, 0);
    SendMessageW(app.list, LB_RESETCONTENT, 0, 0);
    int place = 0;
    for (int i = 0; i < items.count; i++) {
        wchar_t *words = wide(items.items[i]);
        SendMessageW(app.list, LB_ADDSTRING, 0, (LPARAM)words);
        free(words);
        if (same(items.items[i], marked)) place = i;
    }
    SendMessageW(app.list, WM_SETREDRAW, TRUE, 0);
    SetWindowPos(app.list, HWND_TOP, area.left, area.top, area.right - area.left, height,
        SWP_SHOWWINDOW | SWP_NOACTIVATE);
    InvalidateRect(app.list, NULL, TRUE);
    SendMessageW(app.list, LB_SETCURSEL, place, 0);
    app.opened = owner;
    app.list_area = area;
    redraw(with_border(area));
}

/// The arrow of a field, or Down in it: open the full list. Again: close it.
static void toggle_list(ListOf owner) {
    if (app.opened == owner) {
        close_list();
        return;
    }
    Lines items = {};
    char marked[NAME_SIZE] = "";
    if (owner == LIST_HERO) {
        items = hero_list();
        set_text(marked, app.chosen);
    } else if (owner == LIST_TEAM) {
        items = lines_split("radiant\ndire");
        set_text(marked, team_name(app.team));
    } else if (owner == LIST_ROLE) {
        for (int i = 0; i < count_of(ROLES); i++) lines_add(&items, ROLES[i]);
        set_text(marked, app.role);
    } else if (owner == LIST_VOICE) {
        char voice[VOICE_NAME];
        file_voice(&app.file, voice, sizeof voice);
        voice_name(voice, &app.voices, marked, sizeof marked);
        add_voice_names(&items, &app.voices);
    } else {
        switch (editor_kind()) {
            case TEXT_CELL: lines_add(&items, "[beep]"); lines_add(&items, "[ping]"); break;
            case SIDE: items = lines_split("common\nradiant\ndire"); break;
            case ROLE:
                lines_add(&items, "common");
                for (int i = 0; i < count_of(ROLES); i++) lines_add(&items, ROLES[i]);
                break;
            case VOLUME: items = lines_split("100%\n90%\n80%\n70%\n60%\n50%\n40%\n30%\n20%\n10%"); break;
            case END: lines_add(&items, "inf"); break;
            case SPEED: items = lines_split("\nx1.5\nx2\nx3"); break;
            case TTS: lines_add(&items, ""); add_voice_names(&items, &app.voices); break;
            default: return;
        }
        char *text = read_field(app.cell_edit);
        set_text(marked, text);
        free(text);
    }
    open_list(owner, items, marked, 10);
}

static void move_in_list(int step) {
    int place = (int)SendMessageW(app.list, LB_GETCURSEL, 0, 0) + step;
    SendMessageW(app.list, LB_SETCURSEL, clamp(place, 0, max(app.items.count, 1) - 1), 0);
}

/// Rules of the other team do not play. Works at once, also with unsaved changes, and is remembered for the next
/// start.
static void choose_team(Side team) {
    if (team == app.team) return;
    app.team = team;
    lock();
    state.engine.team = team;
    unlock();
    char path[PATH_SIZE + 20];
    snprintf(path, sizeof path, "%s/last_team.txt", root);
    if (!write_file(path, team_name(team))) print("Team ERROR: %s\n", last_error());
    redraw(rect(0, BANNER, app.width, TOP));
    redraw_table();
}

/// The same for the role: rules of other roles do not play. `role` is one of ROLES.
static void choose_role(const char *role) {
    if (same(role, app.role)) return;
    app.role = role;
    lock();
    state.engine.role = role;
    unlock();
    char path[PATH_SIZE + 20];
    snprintf(path, sizeof path, "%s/last_role.txt", root);
    if (!write_file(path, role)) print("Role ERROR: %s\n", last_error());
    redraw(rect(0, BANNER, app.width, TOP));
    redraw_table();
}

/// Take the marked item of the open list.
static void choose_item(void) {
    ListOf owner = app.opened;
    int place = (int)SendMessageW(app.list, LB_GETCURSEL, 0, 0);
    if (!owner || place < 0 || place >= app.items.count) return;
    char item[NAME_SIZE];
    set_text(item, app.items.items[place]);
    close_list();
    if (owner == LIST_HERO) {
        focus_on(FOCUS_TABLE);
        Next next = {.kind = GO_TO_HERO};
        set_text(next.hero, item);
        if (!same(item, app.chosen)) leave(&next);
    } else if (owner == LIST_TEAM) {
        choose_team(same(item, "dire") ? DIRE : RADIANT);
    } else if (owner == LIST_ROLE) {
        choose_role(ROLES[place]);
    } else if (owner == LIST_VOICE) {
        cut_voice_id(item);
        if (!start_change()) return;
        set_file_voice(&app.file, item);
        show_file();
    } else {
        write_field(app.cell_edit, item);
        finish_edit();
    }
}

/// The user typed in the hero field: show the names with this text.
static void search_hero(void) {
    char *text = read_field(app.hero_edit);
    if (!*trim(text) || same(text, app.chosen)) {
        close_list();
    } else {
        lower(text);
        Lines heroes = hero_list();
        open_list(LIST_HERO, search_names(&heroes, trim(text)), "", 8);
        lines_free(&heroes);
    }
    free(text);
}

// -------------------------------------------------------------------- buttons

/// Tab goes through all parts of the window.
static void next_focus(void) {
    int all[FOCUS_BUTTON + BUTTONS] = {FOCUS_HERO, FOCUS_TEAM, FOCUS_ROLE, FOCUS_VOICE}, count = 4;
    for (int i = 0; i < BUTTONS; i++) if (is_enabled(i)) all[count++] = FOCUS_BUTTON + i;
    all[count++] = FOCUS_TABLE;
    int place = count - 1;
    for (int i = 0; i < count; i++) if (all[i] == app.focus) place = i;
    close_list();
    focus_on(all[(place + (is_down(VK_SHIFT) ? count - 1 : 1)) % count]);
}

/// Look for the voices of Windows again. It takes some time, so another thread does it, and tick() shows the result.
static void reload_voices(void) {
    if (!start_thread(voices_thread, NULL)) return;
    app.searching = true;
    redraw(button_area(RELOAD));
    show_status(DIM, "Looking for voices...");
}

/// Put the new voices in all lists and in the table. A cell that the user edits stays open.
static void show_voices(bool found) {
    app.searching = false;
    int line = app.editor_line, column = app.editor_column;
    char *text = read_field(app.cell_edit);
    show_file();
    if (line >= 0) {
        select_line(line);
        open_cell(column);
        write_field(app.cell_edit, text);
    }
    free(text);
    if (found) show_status(DIM, "%d voices found", app.voices.count);
    else show_status(RED, "Can not load the voices");
}

static void use_button(Button button) {
    if (!is_enabled(button)) return;
    switch (button) {
        case RELOAD: reload_voices(); break;
        case MUTE:
            // works at once, for all sounds and speech. Reminders missed while muted are not played later
            lock();
            state.muted = !state.muted;
            unlock();
            show_status(RED, "");
            redraw(button_area(button));
            break;
        case ADD: add_rule(); break;
        case UNDO: go_back(false); break;
        case REDO: go_back(true); break;
        case SAVE: save_changes(&(Next){STAY}); break;
        case BUTTONS: break;
    }
}

static void set_volume(int volume) {
    lock();
    state.volume = clamp(volume, 0, 100);
    unlock();
    redraw(rect(app.width - 260, 98, app.width - 60, 136));
}

static void drag_volume(int x) {
    set_volume((int)round(100.0 * (x - volume_area().left - 8) / (VOLUME_WIDTH - 16)));
}

/// Keep it for the next start, and beep to hear how loud it is.
static void save_volume(void) {
    int volume = get_volume();
    if (volume == saved_volume()) return;
    char path[PATH_SIZE + 20], text[20];
    snprintf(path, sizeof path, "%s/volume.txt", root);
    snprintf(text, sizeof text, "%d", volume);
    if (!write_file(path, text)) print("Volume ERROR: %s\n", last_error());
    beep();
}

// -------------------------------------------------------------------- news from the engine

static HWND top_window(int x, int y) { return GetAncestor(WindowFromPoint((POINT){x, y}), GA_ROOT); }

/// True if the window is minimized, or one other window, like Dota, is on all 4 corners.
static bool is_covered(void) {
    if (IsIconic(app.window)) return true;
    POINT start = {};
    ClientToScreen(app.window, &start);
    int right = start.x + app.width - 1, bottom = start.y + app.height - 1;
    HWND first = top_window(start.x, start.y); // NULL = outside of the screen
    return first && first != app.window && first == top_window(right, start.y)
        && first == top_window(start.x, bottom) && first == top_window(right, bottom);
}

/// The orrery in the banner is a clock: its planets are hour, minute and second of the PC. 12 is at the top.
/// The seconds would wiggle on whole pixels, so there are pictures for the places between the pixels.
static void move_planets(void) {
    SYSTEMTIME time;
    GetLocalTime(&time);
    double second = time.wSecond + time.wMilliseconds / 1000.0;
    double minute = time.wMinute + second / 60.0;
    double hour = time.wHour % 12 + minute / 60.0;
    double parts[PLANETS_COUNT] = {hour / 12.0, minute / 60.0, second / 60.0}; // of the way around, 0 = top
    bool moved = false;
    for (int i = 0; i < PLANETS_COUNT; i++) {
        double angle = parts[i] * 2.0 * 3.14159265358979;
        POINT place = {
            lround((MIDDLE_X + sin(angle) * ORBITS[i]) * PLANET_STEPS),
            lround((MIDDLE_Y - cos(angle) * ORBITS[i]) * PLANET_STEPS),
        };
        moved |= place.x != app.planets[i].x || place.y != app.planets[i].y;
        app.planets[i] = place;
    }
    if (moved) redraw(rect(MIDDLE_X - 35, MIDDLE_Y - 35, MIDDLE_X + 36, MIDDLE_Y + 36));
}

static void show_clock(bool in_match, long long clock, Day day) {
    char text[sizeof app.clock];
    clock_text(in_match, clock, text, sizeof text);
    if (!same(text, app.clock)) {
        set_text(app.clock, text);
        redraw(rect(app.width - 260, 0, app.width, BANNER));
        // dim the rules that will not play again in this match
        for (int i = 0; i < app.rows.count; i++) {
            Row *row = &app.rows.items[i];
            bool ended = row->good && is_ended(&row->rule, in_match, clock);
            if (ended != row->ended) redraw_row(i);
            row->ended = ended;
        }
    }
    if (day != app.day) {
        app.day = day;
        redraw(rect(0, 0, app.width, BANNER));
    }
}

/// Let the rows of this rule glow.
static void start_glow(const Rule *rule, double time) {
    for (int i = 0; i < app.rows.count; i++) {
        if (!app.rows.items[i].good || !same_rule(&app.rows.items[i].rule, rule)) continue;
        int line = app.file.rows.items[i].line, place = 0;
        while (place < app.glowing.count && app.glowing.items[place].line != line) place++;
        if (place == app.glowing.count) push(&app.glowing, (Glow){});
        app.glowing.items[place] = (Glow){line, time};
    }
}

/// Four times per second. Draws nothing while nobody can see the window, because Dota needs the CPU.
static void tick(void) {
    double time = now();
    lock();
    double next = next_second(&state.engine, time);
    Rules fired = state.engine.fired;
    state.engine.fired = (Rules){};
    bool in_match = state.engine.in_match;
    long long clock = state.engine.clock;
    Day day = state.engine.day;
    Search found = state.found;
    bool previews = state.preview != 0;
    state.found = SEARCH_NONE;
    unlock();
    // look right after the game clock changed, so it is never late
    SetTimer(app.window, TICK_TIMER, next >= 0.0 ? min(TICK, (UINT)(next * 1000.0) + 20) : TICK, NULL);
    for (int i = 0; i < fired.count; i++) start_glow(&fired.items[i], time);
    drop(&fired);
    if (found) show_voices(found == SEARCH_GOOD);
    if (!previews) show_playing(-1);
    if (is_covered()) return;
    move_planets();
    show_clock(in_match, clock, day);
    int kept = 0;
    for (int i = 0; i < app.glowing.count; i++) {
        Glow glow = app.glowing.items[i];
        redraw_line(glow.line);
        if (time - glow.start < GLOW_TIME) app.glowing.items[kept++] = glow;
    }
    app.glowing.count = kept;
    if (!app.changed && !is_editing()) load_file(); // never throw away unsaved work
}

// -------------------------------------------------------------------- mouse

/// The mouse is over something else now: light it, and show its name.
static void point_at(Hit hit) {
    if (same_hit(hit, app.hover)) return;
    Hit old = app.hover;
    app.hover = hit;
    redraw_hit(old);
    redraw_hit(hit);
    show_tip((Hit){HIT_NOTHING});
    if ((hit.kind == HIT_BUTTON || hit.kind == HIT_VOLUME) && !app.press.hit.kind) {
        SetTimer(app.window, TIP_TIMER, 400, NULL);
    } else {
        KillTimer(app.window, TIP_TIMER);
    }
    TrackMouseEvent(&(TRACKMOUSEEVENT){sizeof(TRACKMOUSEEVENT), TME_LEAVE, app.window, 0});
    if (is_editing()) return;
    if (hit.kind == HIT_ICON) show_status(DIM, "%s", icon_name(hit.row, hit.item));
    else if (old.kind == HIT_ICON) show_status(RED, "");
}

/// Scroll one step while an arrow is pressed and the mouse is on it. Again after `wait` milliseconds.
static void scroll_arrow(UINT wait) {
    if (app.press.hit.kind != HIT_SCROLL_ARROW) {
        KillTimer(app.window, ARROW_TIMER);
        return;
    }
    if (same_hit(app.hover, app.press.hit)) {
        static const int DOWN[4] = {-1, 1, 0, 0}, RIGHT[4] = {0, 0, -30, 30};
        scroll(app.top + DOWN[app.hover.item], app.left + RIGHT[app.hover.item]);
    }
    SetTimer(app.window, ARROW_TIMER, wait, NULL);
}

static void drag_row(int y) {
    if (!app.press.moved && abs(y - app.press.from) <= 6) return;
    app.press.moved = true;
    RECT body = get_layout().body;
    scroll(app.top + (y < body.top ? -1 : y > body.bottom ? 1 : 0), app.left);
    int distance = y - body.top + ROW / 2;
    app.drop = clamp(app.top + (distance < 0 ? -1 : distance / ROW), 0, app.rows.count);
    redraw_table();
    SetCursor(LoadCursorW(NULL, (LPCWSTR)IDC_SIZEALL));
}

static void mouse_move(int x, int y) {
    Layout l = get_layout();
    int from = app.press.from;
    switch (app.press.hit.kind) {
        case HIT_VOLUME: drag_volume(x); break;
        case HIT_BORDER:
            app.widths[app.press.hit.item] = max(x - from, 40);
            scroll(app.top, app.left);
            redraw_table();
            break;
        case HIT_CELL: drag_row(y); break;
        case HIT_SCROLL_DOWN: {
            RECT bar = thumb_down(&l);
            int space = max(l.down.bottom - l.down.top - (bar.bottom - bar.top), 1);
            int more = max(app.rows.count - l.visible, 0);
            scroll((int)round((double)(y - from - l.down.top) * more / space), app.left);
            break;
        }
        case HIT_SCROLL_RIGHT: {
            RECT bar = thumb_right(&l);
            int space = max(l.right.right - l.right.left - (bar.right - bar.left), 1);
            int more = table_width() - (l.body.right - l.body.left);
            scroll(app.top, (x - from - l.right.left) * more / space);
            break;
        }
        default: point_at(find_hit(x, y));
    }
}

static void mouse_down(int x, int y) {
    show_tip((Hit){HIT_NOTHING});
    Hit hit = find_hit(x, y);
    point_at(hit);
    if (hit.kind == HIT_EDITOR_ARROW) {
        RECT area = editor_area();
        if (editor_kind() == COUNT) step_count(y < (area.top + area.bottom) / 2 ? 1 : -1);
        else toggle_list(LIST_CELL);
        return;
    }
    bool own_list = (hit.kind == HIT_HERO && app.opened == LIST_HERO)
        || (hit.kind == HIT_TEAM && app.opened == LIST_TEAM) || (hit.kind == HIT_ROLE && app.opened == LIST_ROLE)
        || (hit.kind == HIT_VOICE && app.opened == LIST_VOICE);
    if (!own_list) close_list();
    bool on_row = hit.kind == HIT_CHECK || hit.kind == HIT_CELL || hit.kind == HIT_ICON;
    if (!finish_edit() && (on_row || hit.kind == HIT_CHECK_ALL)) return; // wrong value, stay in the cell
    if (hit.kind != HIT_HERO && GetFocus() == app.hero_edit) focus_on(FOCUS_TABLE);

    Layout l = get_layout();
    RECT down = thumb_down(&l), right = thumb_right(&l);
    app.press = (Press){.hit = hit};
    switch (hit.kind) {
        case HIT_BUTTON: case HIT_VOLUME: case HIT_SCROLL_ARROW: break;
        case HIT_BORDER: app.press.from = x - app.widths[hit.item]; break;
        case HIT_CELL: app.press.from = y; break;
        case HIT_SCROLL_DOWN: app.press.from = contains(down, x, y) ? y - down.top : (down.bottom - down.top) / 2; break;
        case HIT_SCROLL_RIGHT:
            app.press.from = contains(right, x, y) ? x - right.left : (right.right - right.left) / 2;
            break;
        default: app.press = (Press){};
    }
    if (app.press.hit.kind) SetCapture(app.window);
    if (on_row) {
        focus_on(FOCUS_TABLE);
        select_line(app.file.rows.items[hit.row].line);
    }
    switch (hit.kind) {
        case HIT_HERO:
            focus_on(FOCUS_HERO);
            toggle_list(LIST_HERO);
            break;
        case HIT_TEAM:
            focus_on(FOCUS_TEAM);
            toggle_list(LIST_TEAM);
            break;
        case HIT_ROLE:
            focus_on(FOCUS_ROLE);
            toggle_list(LIST_ROLE);
            break;
        case HIT_VOICE:
            focus_on(FOCUS_VOICE);
            toggle_list(LIST_VOICE);
            break;
        case HIT_CHECK_ALL:
            if (!app.rows.count || !start_change()) break;
            toggle_all(&app.file);
            show_file();
            break;
        case HIT_CHECK: toggle_rule(); break;
        case HIT_ICON:
            if (hit.item == PLAY_ICON) play_row(hit.row);
            else if (hit.item == DUPLICATE_ICON) duplicate_rule();
            else delete_rule();
            break;
        case HIT_VOLUME: case HIT_SCROLL_DOWN: case HIT_SCROLL_RIGHT: mouse_move(x, y); break;
        case HIT_SCROLL_ARROW: scroll_arrow(300); break; // a short click scrolls only once
        default: break;
    }
}

/// Put a dragged row in front of another one.
static void drop_row(int row, int place) {
    if (row >= app.rows.count || place == row || place == row + 1) return; // the same place
    if (!start_change()) return;
    int from = app.file.rows.items[row].line;
    int to = place < app.rows.count ? app.file.rows.items[place].line : file_end(&app.file);
    shift_row(&app.file, from, to);
    show_file();
    select_line(to > from ? to - 1 : to);
    show_line(app.selected);
}

static void mouse_up(int x, int y) {
    Press press = app.press;
    int drop_place = app.drop;
    app.press = (Press){};
    app.drop = -1;
    ReleaseCapture();
    Hit hit = find_hit(x, y);
    switch (press.hit.kind) {
        case HIT_BUTTON: if (same_hit(hit, press.hit)) use_button(hit.item); break;
        case HIT_VOLUME: save_volume(); break;
        case HIT_CELL:
            if (press.moved) {
                redraw_table();
                if (drop_place >= 0) drop_row(press.hit.row, drop_place);
            } else if (hit.kind == HIT_CELL && hit.item >= 0 && hit.row == press.hit.row) {
                open_cell(hit.item); // a click without dragging
            }
            break;
        case HIT_SCROLL_DOWN: case HIT_SCROLL_RIGHT: case HIT_SCROLL_ARROW: redraw_table(); break;
        default: break;
    }
    point_at(hit);
}

/// Another window took the mouse: forget the dragging.
static void mouse_lost(void) {
    if (!app.press.hit.kind) return;
    app.press = (Press){};
    app.drop = -1;
    redraw_table();
}

static void mouse_wheel(int x, int y, bool up) {
    int step = up ? -1 : 1;
    if (find_hit(x, y).kind == HIT_VOLUME) {
        set_volume(get_volume() - step * 5);
        save_volume();
    } else if (!app.opened && is_down(VK_SHIFT)) {
        scroll(app.top, app.left + step * 60);
    } else if (!app.opened) {
        scroll(app.top + step, app.left);
    }
}

/// Return false if Windows chooses the cursor.
static bool set_cursor(void) {
    POINT mouse;
    GetCursorPos(&mouse);
    ScreenToClient(app.window, &mouse);
    HitKind kind = find_hit(mouse.x, mouse.y).kind;
    LPWSTR cursor = kind == HIT_VOLUME || kind == HIT_ICON ? (LPWSTR)IDC_HAND
        : kind == HIT_BORDER ? (LPWSTR)IDC_SIZEWE : (LPWSTR)IDC_ARROW;
    SetCursor(LoadCursorW(NULL, cursor));
    return true;
}

// -------------------------------------------------------------------- keys

/// Ctrl+Z and Ctrl+Y work everywhere. Return true if the key was used.
static bool undo_key(WPARAM key) {
    bool used = (key == 'Z' || key == 'Y') && is_down(VK_CONTROL);
    if (used) go_back(key == 'Y');
    return used;
}

/// Enter, Escape and arrows work in an open list. Return true if the key was used.
static bool list_key(WPARAM key) {
    if (!app.opened) return false;
    switch (key) {
        case VK_RETURN: choose_item(); return true;
        case VK_ESCAPE: close_list(); return true;
        case VK_DOWN: move_in_list(1); return true;
        case VK_UP: move_in_list(-1); return true;
        case VK_NEXT: move_in_list(9); return true;
        case VK_PRIOR: move_in_list(-9); return true;
        default: return false;
    }
}

static void move_selection(int step) {
    if (!app.rows.count) return;
    int row = selected_row();
    row = row >= 0 ? clamp(row + step, 0, app.rows.count - 1) : 0;
    select_line(app.file.rows.items[row].line);
    show_line(app.selected);
}

/// Keys while no text field is open.
static void window_key(WPARAM key) {
    if (undo_key(key) || list_key(key)) return;
    bool enter = key == VK_RETURN || key == VK_SPACE;
    if (key == VK_TAB) {
        next_focus();
    } else if (app.focus == FOCUS_TEAM) {
        if (enter || key == VK_DOWN) toggle_list(LIST_TEAM);
    } else if (app.focus == FOCUS_ROLE) {
        if (enter || key == VK_DOWN) toggle_list(LIST_ROLE);
    } else if (app.focus == FOCUS_VOICE) {
        if (enter || key == VK_DOWN) toggle_list(LIST_VOICE);
    } else if (app.focus >= FOCUS_BUTTON) {
        if (enter) use_button(app.focus - FOCUS_BUTTON);
    } else if (app.focus == FOCUS_TABLE) {
        int page = get_layout().visible;
        switch (key) {
            case VK_RETURN: open_cell(0); break;
            case VK_SPACE: toggle_rule(); break;
            case VK_DELETE: delete_rule(); break;
            case VK_UP: move_selection(-1); break;
            case VK_DOWN: move_selection(1); break;
            case VK_PRIOR: move_selection(-page); break;
            case VK_NEXT: move_selection(page); break;
        }
    }
}

/// Keys in a text field. Return true if the field must not get the key.
static bool field_key(HWND field, WPARAM key) {
    if (undo_key(key) || list_key(key)) return true;
    if (field == app.hero_edit) {
        switch (key) {
            case VK_DOWN: toggle_list(LIST_HERO); return true;
            case VK_TAB: next_focus(); return true;
            case VK_ESCAPE: focus_on(FOCUS_TABLE); return true;
            default: return false;
        }
    }
    bool count = editor_kind() == COUNT;
    switch (key) {
        case VK_RETURN: finish_edit(); return true;
        case VK_ESCAPE: close_editor(); return true;
        case VK_TAB: next_cell(is_down(VK_SHIFT)); return true;
        case VK_UP: if (count) step_count(1); return count;
        case VK_DOWN:
            if (count) step_count(-1);
            else toggle_list(LIST_CELL);
            return true;
        default: return false;
    }
}

// -------------------------------------------------------------------- messages of Windows

static void resize(int width, int height) {
    close_list();
    resize_canvas(width, height);
    app.width = width;
    app.height = height;
    scroll(app.top, app.left);
    redraw_all();
}

/// Return false if the app is already working. Then it does not get this message.
static bool start_work(void) {
    if (app.busy) return false;
    app.busy = true;
    return true;
}

/// Open the message box that the app wants. The window lives on while it is open.
static void end_work(void) {
    while (app.question.kind) {
        Question question = app.question;
        app.question = (Question){};
        app.busy = false;
        int answer = show_question(&question);
        app.busy = true;
        use_answer(&question, answer);
        free(question.text);
    }
    app.busy = false;
}

/// Return false if Windows must handle the message.
static bool handle(UINT message, WPARAM a, LPARAM b) {
    int x = (short)LOWORD(b), y = (short)HIWORD(b); // of a mouse message
    switch (message) {
        case WM_PAINT: paint(); return true;
        case WM_SIZE:
            if (a == SIZE_MINIMIZED) return false;
            resize(x, y);
            return true;
        case WM_TIMER:
            if (a == TICK_TIMER) {
                tick();
            } else if (a == ARROW_TIMER) {
                scroll_arrow(50);
            } else {
                KillTimer(app.window, TIP_TIMER);
                show_tip(app.hover);
            }
            return true;
        case WM_LBUTTONDOWN: mouse_down(x, y); return true;
        case WM_MOUSEMOVE: mouse_move(x, y); return true;
        case WM_LBUTTONUP: mouse_up(x, y); return true;
        case WM_CAPTURECHANGED: mouse_lost(); return true;
        case WM_MOUSELEAVE: point_at((Hit){HIT_NOTHING}); return true;
        case WM_MOUSEWHEEL: {
            POINT mouse = {x, y};
            ScreenToClient(app.window, &mouse);
            mouse_wheel(mouse.x, mouse.y, (short)HIWORD(a) > 0);
            return true;
        }
        case WM_KEYDOWN: window_key(a); return true;
        case WM_SETFOCUS:
            // the window has the keys again, for example after another program. An open cell gets them back
            if (is_editing()) SetFocus(app.cell_edit);
            else if (app.focus == FOCUS_HERO) app.focus = FOCUS_TABLE;
            return true;
        case WM_COMMAND:
            if ((HWND)b == app.hero_edit && HIWORD(a) == EN_CHANGE) search_hero();
            if ((HWND)b == app.hero_edit && HIWORD(a) == EN_KILLFOCUS) close_hero();
            return true;
        case WM_CLOSE: leave(&(Next){CLOSE_WINDOW}); return true;
        default: return false;
    }
}

/// One item of the open list.
static void draw_item(const DRAWITEMSTRUCT *item) {
    if (item->itemID == (UINT)-1) return; // empty list
    bool marked = item->itemState & ODS_SELECTED;
    LRESULT size = SendMessageW(item->hwndItem, LB_GETTEXTLEN, item->itemID, 0);
    wchar_t *text = make((max(size, 0) + 1) * sizeof(wchar_t));
    SendMessageW(item->hwndItem, LB_GETTEXT, item->itemID, (LPARAM)text);
    HBRUSH brush = CreateSolidBrush(windows_color(marked ? SELECTED : PANEL));
    FillRect(item->hDC, &item->rcItem, brush);
    DeleteObject(brush);
    RECT area = item->rcItem;
    area.left += 5;
    HGDIOBJ old = SelectObject(item->hDC, fonts[FONT_TEXT]);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, windows_color(marked ? WHITE : INK));
    DrawTextW(item->hDC, text, -1, &area, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    SelectObject(item->hDC, old);
    free(text);
}

/// Size of the window with its borders.
static POINT window_size(int width, int height) {
    RECT area = {0, 0, width, height};
    AdjustWindowRectEx(&area, WS_OVERLAPPEDWINDOW, FALSE, 0);
    return (POINT){area.right - area.left, area.bottom - area.top};
}

static LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM a, LPARAM b) {
    switch (message) {
        // these can come while the app works
        case WM_DESTROY: PostQuitMessage(0); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_GETMINMAXINFO: ((MINMAXINFO *)b)->ptMinTrackSize = window_size(1138, 380); return 0;
        case WM_CTLCOLOREDIT: case WM_CTLCOLORLISTBOX:
            SetTextColor((HDC)a, windows_color(INK));
            SetBkColor((HDC)a, windows_color(PANEL));
            return (LRESULT)app.brush;
        case WM_DRAWITEM: draw_item((const DRAWITEMSTRUCT *)b); return TRUE;
    }
    if (message == WM_SETCURSOR) {
        bool inside = (HWND)a == window && LOWORD(b) == HTCLIENT;
        return inside && !app.busy ? set_cursor() : DefWindowProcW(window, message, a, b);
    }
    if (start_work()) {
        bool used = handle(message, a, b);
        end_work();
        if (used) return 0;
    }
    return DefWindowProcW(window, message, a, b);
}

/// Text fields: some keys belong to the window.
static LRESULT CALLBACK field_proc(HWND field, UINT message, WPARAM a, LPARAM b) {
    // Tab, Enter, Escape, Ctrl+Y, Ctrl+Z: Windows would only beep, or undo itself
    if (message == WM_CHAR && (a == 9 || a == 13 || a == 27 || a == 25 || a == 26)) return 0;
    // first click in the hero field: select all, ready to type
    bool first_click = message == WM_LBUTTONDOWN && field == app.hero_edit && GetFocus() != field;
    if ((message == WM_KEYDOWN || first_click) && start_work()) {
        bool used = true;
        if (first_click) {
            close_list();
            finish_edit();
            focus_on(FOCUS_HERO);
        } else {
            used = field_key(field, a);
        }
        end_work();
        if (used) return 0;
    }
    return CallWindowProcW(app.old_field, field, message, a, b);
}

/// Open list: the mouse marks an item, a click takes it. The text field keeps the focus.
static LRESULT CALLBACK list_proc(HWND list, UINT message, WPARAM a, LPARAM b) {
    switch (message) {
        case WM_MOUSEMOVE: {
            LRESULT found = SendMessageW(list, LB_ITEMFROMPOINT, 0, b);
            if (HIWORD(found) == 0 && found != SendMessageW(list, LB_GETCURSEL, 0, 0)) {
                SendMessageW(list, LB_SETCURSEL, found, 0);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: return 0;
        case WM_LBUTTONUP:
            if (start_work()) {
                choose_item();
                end_work();
            }
            return 0;
    }
    return CallWindowProcW(app.old_list, list, message, a, b);
}

/// A text field or a list in the window.
static HWND make_child(const wchar_t *class_name, DWORD style) {
    return CreateWindowExW(0, class_name, L"", WS_CHILD | WS_CLIPSIBLINGS | style, 0, 0, 10, 10, app.window, NULL,
        GetModuleHandleW(NULL), NULL);
}

static void make_window(void) {
    HINSTANCE instance = GetModuleHandleW(NULL);
    WNDCLASSW kind = {.lpfnWndProc = window_proc, .hInstance = instance, .lpszClassName = L"Dota2Reminder",
        .hIcon = LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, 32, 32, 0)};
    RegisterClassW(&kind);
    load_fonts();
    app.brush = CreateSolidBrush(windows_color(PANEL));
    POINT size = window_size(1382, 640);
    app.window = CreateWindowExW(0, kind.lpszClassName, L"Dota 2 reminders", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, size.x, size.y, NULL, NULL, instance, NULL);
    SendMessageW(app.window, WM_SETICON, ICON_SMALL,
        (LPARAM)LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, 16, 16, 0));
    BOOL dark = TRUE; // title. Old Windows versions ignore it
    DwmSetWindowAttribute(app.window, 20, &dark, sizeof dark);

    app.hero_edit = make_child(L"EDIT", WS_VISIBLE | ES_AUTOHSCROLL);
    app.cell_edit = make_child(L"EDIT", ES_AUTOHSCROLL);
    app.list = make_child(L"LISTBOX", WS_VSCROLL | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT);
    HWND fields[] = {app.hero_edit, app.cell_edit};
    for (int i = 0; i < count_of(fields); i++) {
        app.old_field = (WNDPROC)SetWindowLongPtrW(fields[i], GWLP_WNDPROC, (LONG_PTR)field_proc);
        SendMessageW(fields[i], WM_SETFONT, (WPARAM)fonts[FONT_TEXT], 0);
        SendMessageW(fields[i], EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, 0);
    }
    app.old_list = (WNDPROC)SetWindowLongPtrW(app.list, GWLP_WNDPROC, (LONG_PTR)list_proc);
    MoveWindow(app.hero_edit, 64, 107, 180, 19, FALSE);
    SendMessageW(app.list, LB_SETITEMHEIGHT, 0, LIST_ROW);
    SetWindowTheme(app.list, L"DarkMode_Explorer", NULL); // dark scrollbar
}

static void load_pictures(void) {
    app.pictures.day = read_picture(BANNER_DAY, sizeof BANNER_DAY);
    app.pictures.night = read_picture(BANNER_NIGHT, sizeof BANNER_NIGHT);
    app.pictures.planets = read_picture(PLANETS, sizeof PLANETS);
    app.pictures.digits = read_picture(DIGITS, sizeof DIGITS);
    app.pictures.sun = read_picture(SUN, sizeof SUN);
    app.pictures.moon = read_picture(MOON, sizeof MOON);
    app.pictures.icons = read_picture(ICONS, sizeof ICONS);
    app.pictures.checked = read_picture(CHECKED, sizeof CHECKED);
    app.pictures.unchecked = read_picture(UNCHECKED, sizeof UNCHECKED);
    app.pictures.mixed = read_picture(MIXED, sizeof MIXED);
}

/// The hero, the team and the role of the last time.
static void load_last_choice(void) {
    char path[PATH_SIZE + 20];
    snprintf(path, sizeof path, "%s/last_hero.txt", root);
    char *text = read_file(path);
    Lines heroes = hero_list();
    bool known = text && lines_find(&heroes, trim(text)) >= 0;
    set_text(app.chosen, known ? trim(text) : "Default");
    lines_free(&heroes);
    free(text);
    snprintf(path, sizeof path, "%s/last_team.txt", root);
    text = read_file(path);
    app.team = text && same(trim(text), "dire") ? DIRE : RADIANT;
    free(text);
    snprintf(path, sizeof path, "%s/last_role.txt", root);
    text = read_file(path);
    app.role = ROLES[0];
    for (int i = 0; text && i < count_of(ROLES); i++) if (same(trim(text), ROLES[i])) app.role = ROLES[i];
    free(text);
    lock();
    state.engine.team = app.team;
    state.engine.role = app.role;
    hero_id(app.chosen, state.engine.hero, sizeof state.engine.hero);
    unlock();
    write_field(app.hero_edit, app.chosen);
}

/// Open the window. Returns when the user closed it.
static void run_window(void) {
    make_window();
    load_pictures();
    load_last_choice();
    memcpy(app.widths, WIDTHS, sizeof WIDTHS);
    clock_text(false, 0, app.clock, sizeof app.clock);
    RECT size;
    GetClientRect(app.window, &size);
    resize(size.right, size.bottom);
    load_file();
    move_planets(); // also if another window covers this one
    tick(); // starts the timer
    ShowWindow(app.window, SW_SHOWDEFAULT);
    app.busy = false;
    MSG message;
    while (GetMessageW(&message, NULL, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}
