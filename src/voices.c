// Voices of this computer and TTS_options.txt. Windows speaks with SAPI, a COM library.
#pragma once
#include "rules.c"

/// An installed voice and its COM object.
typedef struct { char name[VOICE_NAME]; ISpObjectToken *object; } Token;
typedef struct { Token *items; int count, room; } Tokens;

/// One row of TTS_options.txt.
typedef struct { long long id; char name[VOICE_NAME], language[100], gender[40]; } VoiceRow;
typedef struct { VoiceRow *items; int count, room; } VoiceRows;

/// New speaker with the default voice of Windows. NULL = error.
static ISpVoice *new_speaker(void) {
    ISpVoice *speaker = NULL;
    HRESULT result = CoCreateInstance(&CLSID_SpVoice, NULL, CLSCTX_ALL, &IID_ISpVoice, (void **)&speaker);
    return SUCCEEDED(result) ? speaker : NULL;
}

/// Name, language or gender of a voice. Empty if it is unknown.
static void read_attribute(ISpObjectToken *token, const wchar_t *name, char *out, size_t size) {
    *out = 0;
    ISpDataKey *key = NULL;
    if (FAILED(ISpObjectToken_OpenKey(token, L"Attributes", &key)) || !key) return;
    wchar_t *words = NULL;
    if (SUCCEEDED(ISpDataKey_GetStringValue(key, name, &words)) && words) {
        char *text = narrow(words);
        snprintf(out, size, "%s", text);
        free(text);
        CoTaskMemFree(words);
    }
    ISpDataKey_Release(key);
}

static bool has_token(const Tokens *tokens, const char *name) {
    for (int i = 0; i < tokens->count; i++) if (same(tokens->items[i].name, name)) return true;
    return false;
}

static void add_tokens(Tokens *tokens, ISpObjectTokenCategory *category, const wchar_t *place) {
    IEnumSpObjectTokens *list = NULL;
    if (FAILED(ISpObjectTokenCategory_SetId(category, place, FALSE))) return;
    if (FAILED(ISpObjectTokenCategory_EnumTokens(category, NULL, NULL, &list)) || !list) return;
    Token token = {};
    while (IEnumSpObjectTokens_Next(list, 1, &token.object, NULL) == S_OK) {
        read_attribute(token.object, L"Name", token.name, sizeof token.name);
        if (*token.name && !has_token(tokens, token.name)) push(tokens, token);
        else ISpObjectToken_Release(token.object);
    }
    IEnumSpObjectTokens_Release(list);
}

/// All installed voices with their names.
static Tokens find_tokens(void) {
    // normal voices, and the newer ones of Windows 10. Most programs find only the normal ones
    static const wchar_t *const PLACES[] = {
        L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech\\Voices",
        L"HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Speech_OneCore\\Voices",
    };
    Tokens tokens = {};
    for (int i = 0; i < count_of(PLACES); i++) {
        ISpObjectTokenCategory *category = NULL;
        HRESULT result = CoCreateInstance(&CLSID_SpObjectTokenCategory, NULL, CLSCTX_ALL,
            &IID_ISpObjectTokenCategory, (void **)&category);
        if (FAILED(result)) continue;
        add_tokens(&tokens, category, PLACES[i]);
        ISpObjectTokenCategory_Release(category);
    }
    return tokens;
}

static void free_tokens(Tokens *tokens) {
    for (int i = 0; i < tokens->count; i++) ISpObjectToken_Release(tokens->items[i].object);
    drop(tokens);
}

/// "809" -> "en-GB". Empty if it is unknown.
static void read_language(const char *code, char *out, size_t size) {
    wchar_t words[LOCALE_NAME_MAX_LENGTH] = L"";
    LCIDToLocaleName(strtoul(code, NULL, 16), words, LOCALE_NAME_MAX_LENGTH, 0); // it stops at a ;
    char *text = narrow(words);
    snprintf(out, size, "%s", text);
    free(text);
}

static void add_voice_row(Text *text, const char *id, const char *name, const char *language, const char *gender) {
    add_padded(text, id, 3);
    add_text(text, "| ");
    add_padded(text, name, 30);
    add_text(text, "| ");
    add_padded(text, language, 9);
    add_text(text, "| ");
    add_text(text, gender);
    add_text(text, "\n");
}

static int compare_rows(const void *a, const void *b) {
    long long first = ((const VoiceRow *)a)->id, second = ((const VoiceRow *)b)->id;
    return (first > second) - (first < second);
}

/// Text of TTS_options.txt. Voices of the old file keep their id, new ones get the next ids.
static char *make_table(const Voices *old, VoiceRows *rows) {
    long long last = 0;
    for (int i = 0; i < old->count; i++) last = max(last, old->items[i].id);
    for (int i = 0; i < rows->count; i++) {
        VoiceRow *row = &rows->items[i];
        row->id = 0;
        for (int k = 0; k < old->count && !row->id; k++) {
            if (same(old->items[k].name, row->name)) row->id = old->items[k].id;
        }
        if (!row->id) row->id = ++last;
    }
    if (rows->count) qsort(rows->items, rows->count, sizeof(VoiceRow), compare_rows);
    Text text = {};
    add_text(&text, "// Voices of this computer. Run tts_options.bat to fill again.\n// Use id in reminder files.\n\n");
    add_voice_row(&text, "id", "voice", "language", "gender");
    for (int i = 0; i < rows->count; i++) {
        const VoiceRow *row = &rows->items[i];
        char id[24];
        snprintf(id, sizeof id, "%lld", row->id);
        add_voice_row(&text, id, row->name, row->language, row->gender);
    }
    return text.data;
}

/// Fill TTS_options.txt with voices that really work. Return false if it did not work.
static bool update_voices(void) {
    ISpVoice *speaker = new_speaker();
    if (!speaker) {
        print("ERROR Windows can not speak\n");
        return false;
    }
    Tokens tokens = find_tokens();
    VoiceRows rows = {};
    for (int i = 0; i < tokens.count; i++) {
        ISpObjectToken *token = tokens.items[i].object;
        if (FAILED(ISpVoice_SetVoice(speaker, token))) continue;
        VoiceRow row = {};
        char code[100];
        set_text(row.name, tokens.items[i].name);
        read_attribute(token, L"Language", code, sizeof code);
        read_language(code, row.language, sizeof row.language);
        read_attribute(token, L"Gender", row.gender, sizeof row.gender);
        push(&rows, row);
    }
    free_tokens(&tokens);
    ISpVoice_Release(speaker);
    if (!rows.count) {
        print("ERROR no voices found.\n");
        return false;
    }
    char path[PATH_SIZE + 20];
    snprintf(path, sizeof path, "%s/TTS_options.txt", root);
    Voices old = read_options();
    char *text = make_table(&old, &rows);
    print("%s\n", text);
    bool good = write_file(path, text);
    if (!good) print("ERROR %s\n", last_error());
    free(text);
    drop(&old);
    drop(&rows);
    return good;
}
