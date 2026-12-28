// Edits the lines of one reminder file. Comments and other lines stay as they are.
#pragma once
#include "rules.c"

/// One row of the table.
typedef struct {
    int line; // number of the line in the file
    Cells cells;
    bool disabled; // has // in front
} FileRow;

typedef struct {
    char path[PATH_SIZE];
    const char *newline;
    Lines lines;
    struct { FileRow *items; int count, room; } rows;
    int header; // number of this line, or -1
    int tts;
} ReminderFile;

/// For files without a header line.
static const char HEADER_LINE[] = "reminder | start | end | interval | reading speed | count | TTS |";

static void free_rows(ReminderFile *f) {
    for (int i = 0; i < f->rows.count; i++) free(f->rows.items[i].cells.buffer);
    drop(&f->rows);
}

static void free_file(ReminderFile *f) {
    free_rows(f);
    lines_free(&f->lines);
}

/// Find the rows after the lines changed.
static void read_rows(ReminderFile *f) {
    free_rows(f);
    f->header = f->tts = -1;
    char *all = lines_join(&f->lines, "\n");
    char *text = strip_comments(all);
    Lines lines = lines_split(text);
    for (int i = 0; i < lines.count; i++) {
        char *line = trim(lines.items[i]);
        if (!*line) continue;
        if (starts_with(line, "//")) {
            // a comment, or a disabled row if it has all the cells
            line = trim(line + 2);
            if (count_letter(line, '|') >= OLD_CELLS - 1 && !is_header(line)) {
                push(&f->rows, (FileRow){i, split_row(line), true});
            }
        } else if (is_header(line)) {
            f->header = i;
        } else if (read_tts(line)) {
            f->tts = i;
        } else {
            push(&f->rows, (FileRow){i, split_row(line), false});
        }
    }
    lines_free(&lines);
    free(text);
    free(all);
}

static ReminderFile parse_file(const char *path, const char *text) {
    ReminderFile file = {.newline = strstr(text, "\r\n") ? "\r\n" : "\n", .lines = lines_split(skip_bom(text))};
    set_text(file.path, path);
    read_rows(&file);
    return file;
}

/// Place of a line in `rows`, or -1.
static int find_line(const ReminderFile *f, int line) {
    for (int i = 0; i < f->rows.count; i++) if (f->rows.items[i].line == line) return i;
    return -1;
}

/// Voice of the TTS line.
static void file_voice(const ReminderFile *f, char *out, size_t size) {
    *out = 0;
    if (f->tts < 0) return;
    char *line = copy_text(f->lines.items[f->tts]);
    const char *voice = read_tts(trim(line));
    if (voice) snprintf(out, size, "%s", voice);
    free(line);
}

/// Takes over `line`.
static void set_line(ReminderFile *f, int number, char *line) {
    free(f->lines.items[number]);
    f->lines.items[number] = line;
}

static void set_file_voice(ReminderFile *f, const char *voice) {
    Text line = {};
    add_text(&line, "TTS: ");
    add_text(&line, voice);
    if (f->tts >= 0) {
        set_line(f, f->tts, line.data);
    } else {
        int place = f->header >= 0 ? f->header : f->rows.count ? f->rows.items[0].line : f->lines.count;
        lines_insert(&f->lines, place, line.data);
    }
    read_rows(f);
}

/// The first 7 cells are always there, side, volume and role only if they or a later one are not empty.
static int used_cells(const char *const cells[CELLS]) {
    for (int i = CELLS; i > OLD_CELLS; i--) if (*cells[i - 1]) return i;
    return OLD_CELLS;
}

/// Older files have no side, volume and role: write the names of these columns in the header line.
static void name_columns(ReminderFile *f, int wanted) {
    if (f->header < 0) return;
    const char *old = f->lines.items[f->header];
    int count = count_letter(old, '|');
    size_t size = strlen(old);
    while (size > 0 && is_space(old[size - 1])) size--;
    if (count < OLD_CELLS || count >= wanted || old[size - 1] != '|') return;
    Text line = {};
    add_part(&line, old, size);
    static const char *const NAMES[] = {" side    |", " volume |", " role         |"};
    for (int i = count; i < wanted; i++) add_text(&line, NAMES[i - OLD_CELLS]);
    set_line(f, f->header, line.data);
}

/// Text of one row. Same column widths as the header line. Side, volume and role are only there if the row or the header
/// line has them, so older files stay as they are. Give it back with `free`.
static char *make_line(const ReminderFile *f, const char *const cells[CELLS], bool disabled) {
    const char *header = f->header >= 0 ? f->lines.items[f->header] : HEADER_LINE;
    int count = min(max(count_letter(header, '|'), used_cells(cells)), CELLS);
    Text line = {};
    add_text(&line, disabled ? "//" : "");
    for (int i = 0; i < count; i++) {
        size_t size = strcspn(header, "|");
        int width = letters(header, size) - 1; // without the space before |
        header += size + (header[size] == '|');
        if (i > 0) add_text(&line, " ");
        add_padded(&line, cells[i], i > 0 ? width - 1 : width);
        add_text(&line, " |");
    }
    return line.data;
}

/// Line number below the last row.
static int file_end(const ReminderFile *f) {
    int last = f->rows.count ? max(f->header, f->rows.items[f->rows.count - 1].line) : f->header;
    return last >= 0 ? last + 1 : f->lines.count;
}

/// New row without text at this line. It is disabled, the app can not play it.
static void add_row(ReminderFile *f, int number) {
    lines_insert(&f->lines, number, make_line(f, (const char *[]){"", "00:00", "inf", "", "", "", "", "", "", ""}, true));
    read_rows(f);
}

/// Change one cell. A row without text is always disabled. It turns on when it gets its text.
static void edit_cell(ReminderFile *f, int number, int column, const char *text) {
    int place = find_line(f, number);
    if (place < 0) return;
    const FileRow *row = &f->rows.items[place];
    const char *cells[CELLS];
    for (int i = 0; i < CELLS; i++) cells[i] = i == column ? text : row->cells.at[i];
    name_columns(f, used_cells(cells));
    bool off = !*cells[TEXT_CELL] || (row->disabled && *row->cells.at[TEXT_CELL]);
    set_line(f, number, make_line(f, cells, off));
    read_rows(f);
}

/// Put a row in front of another line.
static void shift_row(ReminderFile *f, int number, int place) {
    char *line = lines_take(&f->lines, number);
    lines_insert(&f->lines, place > number ? place - 1 : place, line);
    read_rows(f);
}

/// Disabled row = comment, the app skips it. Call `read_rows` after it.
static void toggle_place(ReminderFile *f, int place) {
    const FileRow *row = &f->rows.items[place];
    char *old = copy_text(f->lines.items[row->line]);
    const char *line = trim(old);
    char *full = NULL;
    if (count_letter(line, '|') < OLD_CELLS - 1) {
        // a short row needs all cells, or it looks like a comment
        line = full = make_line(f, (const char *const *)row->cells.at, false);
    }
    Text new = {};
    if (row->disabled && starts_with(line, "//")) {
        line += 2;
        while (is_space(*line)) line++;
        add_text(&new, line);
    } else {
        add_text(&new, "//");
        add_text(&new, line);
    }
    set_line(f, row->line, new.data);
    free(full);
    free(old);
}

static void toggle_row(ReminderFile *f, int number) {
    int place = find_line(f, number);
    if (place >= 0) toggle_place(f, place);
    read_rows(f);
}

/// All rules on. If they are all on already: all off. Rows without text stay off.
static void toggle_all(ReminderFile *f) {
    bool some_off = false;
    for (int i = 0; i < f->rows.count; i++) {
        some_off |= f->rows.items[i].disabled && *f->rows.items[i].cells.at[TEXT_CELL];
    }
    for (int i = 0; i < f->rows.count; i++) {
        const FileRow *row = &f->rows.items[i];
        if (some_off ? row->disabled && *row->cells.at[TEXT_CELL] : !row->disabled) toggle_place(f, i);
    }
    read_rows(f);
}

static void duplicate_row(ReminderFile *f, int number) {
    lines_insert(&f->lines, number + 1, copy_text(f->lines.items[number]));
    read_rows(f);
}

static void delete_row(ReminderFile *f, int number) {
    free(lines_take(&f->lines, number));
    read_rows(f);
}

static bool save_file(const ReminderFile *f) {
    char *text = lines_join(&f->lines, f->newline);
    bool good = replace_file(f->path, text);
    free(text);
    return good;
}
