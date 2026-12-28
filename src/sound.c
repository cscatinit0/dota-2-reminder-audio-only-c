// Beeps and speech, and the state that all threads share.
#pragma once
#include "engine.c"
#include "voices.c"

// 0 to 1, at volume 100: as loud as the voices of Windows (-18 LUFS). High tones sound louder, so ping is smaller
constexpr double BEEP_VOLUME = 0.19;
constexpr double PING_VOLUME = 0.15;
constexpr int SOUND_RATE = 44100;

typedef enum { SEARCH_NONE, SEARCH_GOOD, SEARCH_BAD } Search;

/// All threads share this. Use it only between `lock` and `unlock`, and never wait there.
static struct {
    SRWLOCK lock;
    Engine engine;
    bool muted;
    int volume; // 0 to 100
    Search found; // result of the search for voices, the window takes it out
    int preview; // number of the rule that plays because the user clicked on Play, 0 = none
    int last_preview;
} state;

static HANDLE news; // event: new data from Dota
static HANDLE one_sound; // one sound at a time
static HANDLE one_speech; // one text at a time

// Only while holding `one_speech`.
static ISpVoice *speaker; // NULL = none
static char speaker_voice[VOICE_NAME];

static void lock(void) { AcquireSRWLockExclusive(&state.lock); }
static void unlock(void) { ReleaseSRWLockExclusive(&state.lock); }

static bool is_muted(void) {
    lock();
    bool muted = state.muted;
    unlock();
    return muted;
}

/// True if this must be silent now: muted, or a preview that the user stopped. Reminders of the match have the number 0.
static bool is_stopped(int preview) {
    lock();
    bool stopped = state.muted || (preview && preview != state.preview);
    unlock();
    return stopped;
}

static void stop_preview(void) {
    lock();
    state.preview = 0;
    unlock();
}

static int get_volume(void) {
    lock();
    int volume = state.volume;
    unlock();
    return volume;
}

/// Volume of a rule: `percent` of the volume of the app. Never 0 by rounding.
static int part_of(int volume, int percent) {
    return volume <= 0 || percent <= 0 ? 0 : max((volume * percent + 50) / 100, 1);
}

static int saved_volume(void) {
    char path[PATH_SIZE + 20];
    snprintf(path, sizeof path, "%s/volume.txt", root);
    char *text = read_file(path);
    if (!text) return 100;
    char *end, *start = trim(text);
    long volume = strtol(start, &end, 10);
    if (end == start || *end) volume = 100;
    free(text);
    return min(max(volume, 0), 100);
}

static void start_state(void) {
    state.engine = new_engine();
    state.volume = saved_volume();
    news = CreateEventW(NULL, FALSE, FALSE, NULL);
    one_sound = CreateMutexW(NULL, FALSE, NULL);
    one_speech = CreateMutexW(NULL, FALSE, NULL);
}

// -------------------------------------------------------------------- beeps

/// Volume 0 to 100 -> 0 to 1. Speech of Windows gets 0.25 dB quieter with each step, so the sounds must do the same.
static double loudness(int volume) { return volume <= 0 ? 0.0 : pow(10.0, (volume - 100) * 0.25 / 20.0); }

/// A small wav sound in memory: count beeps with short pauses. `volume` is 0 to 1. Give it back with `free`.
static unsigned char *make_sound(double tone, double seconds, int count, double volume, size_t *size) {
    struct {
        char riff[4]; DWORD rest; char wave[8]; DWORD format_size; WORD format, channels;
        DWORD rate, bytes_per_second; WORD bytes, bits; char data[4]; DWORD data_size;
    } head = {
        .riff = {'R', 'I', 'F', 'F'}, .wave = {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '}, .format_size = 16,
        .format = WAVE_FORMAT_PCM, .channels = 1, .rate = SOUND_RATE, .bytes_per_second = SOUND_RATE * 2, .bytes = 2,
        .bits = 16, .data = {'d', 'a', 't', 'a'},
    };
    static_assert(sizeof head == 44);
    double loud = volume * 32767.0;
    int length = (int)(SOUND_RATE * seconds), pause = (int)(SOUND_RATE * 0.08);
    head.data_size = (length + pause) * 2 * count;
    head.rest = 36 + head.data_size;
    *size = sizeof head + head.data_size;
    unsigned char *wav = make(*size); // zeros = silence
    memcpy(wav, &head, sizeof head);
    short *samples = (short *)(wav + sizeof head);
    for (int i = 0; i < count; i++) {
        for (int n = 0; n < length; n++) samples[n] = (short)(sin(2.0 * 3.14159265358979 * tone * n / SOUND_RATE) * loud);
        samples += length + pause;
    }
    return wav;
}

static void play_sound(const Play *play) {
    WaitForSingleObject(one_sound, INFINITE);
    for (int i = 0; i < play->count && !is_stopped(play->preview); i++) {
        if (i > 0) Sleep(200);
        size_t size;
        double loud = loudness(part_of(get_volume(), play->volume));
        unsigned char *wav = play->sound == BEEP
            ? make_sound(800.0, 0.25, 1, BEEP_VOLUME * loud, &size)
            : make_sound(1500.0, 0.15, 3, PING_VOLUME * loud, &size);
        // it returns after the sound
        if (!PlaySoundW((const wchar_t *)wav, NULL, SND_MEMORY | SND_NODEFAULT | SND_SYNC)) print("Sound ERROR\n");
        free(wav);
    }
    ReleaseMutex(one_sound);
}

// -------------------------------------------------------------------- speech

/// Speed of Windows is -10 to 10, 10 = 3 times faster.
static int speech_rate(double speed) { return (int)fmin(fmax(round(10.0 * log(speed) / log(3.0)), -10.0), 10.0); }

/// Return false if there is no such voice.
static bool set_voice(const char *voice) {
    if (!*voice) return true;
    Tokens tokens = find_tokens();
    bool good = false;
    for (int i = 0; i < tokens.count && !good; i++) {
        good = _stricmp(tokens.items[i].name, voice) == 0
            && SUCCEEDED(ISpVoice_SetVoice(speaker, tokens.items[i].object));
    }
    free_tokens(&tokens);
    if (!good) print("Voice not found: %s\n", voice);
    return good;
}

static void close_speaker(void) {
    if (speaker) ISpVoice_Release(speaker);
    speaker = NULL;
}

/// Returns when the text was spoken, or it must stop. Return false after an error.
static bool speak_once(const wchar_t *text, const Play *play) {
    const char *voice = play->voice;
    if (!speaker || !same(voice, speaker_voice)) {
        close_speaker();
        speaker = new_speaker(); // starts with the default voice of Windows
        if (!speaker) return false;
        set_text(speaker_voice, set_voice(voice) ? voice : "?"); // look for it again next time
    }
    if (FAILED(ISpVoice_SetOutput(speaker, NULL, TRUE))) return false; // default device, it can change any time
    if (FAILED(ISpVoice_SetRate(speaker, speech_rate(play->speed)))) return false;
    if (FAILED(ISpVoice_SetVolume(speaker, (USHORT)part_of(get_volume(), play->volume)))) return false;
    if (FAILED(ISpVoice_Speak(speaker, text, SPF_ASYNC | SPF_IS_NOT_XML, NULL))) return false;
    HRESULT result;
    while ((result = ISpVoice_WaitUntilDone(speaker, 100)) == S_FALSE) {
        if (is_stopped(play->preview)) return SUCCEEDED(ISpVoice_Speak(speaker, NULL, SPF_PURGEBEFORESPEAK, NULL));
    }
    return SUCCEEDED(result);
}

static void speak(const Play *play) {
    wchar_t *text = wide(play->text);
    WaitForSingleObject(one_speech, INFINITE);
    for (int i = 0; i < play->count && !is_stopped(play->preview); i++) {
        print("%s\n", play->text);
        if (!speak_once(text, play)) {
            print("Speech ERROR\n");
            close_speaker(); // start again with the next text
        }
    }
    ReleaseMutex(one_speech);
    free(text);
}

// -------------------------------------------------------------------- threads

/// Plays one after another, first one first.
static DWORD WINAPI play_thread(void *data) {
    Plays *plays = data;
    for (int i = 0; i < plays->count; i++) {
        const Play *play = &plays->items[i];
        if (play->sound == SPEECH) speak(play);
        else play_sound(play);
        lock();
        if (state.preview == play->preview) state.preview = 0; // ready, the window shows it
        unlock();
    }
    drop(plays);
    free(plays);
    return 0;
}

/// Play in the background. Takes over the list.
static void play_all(Plays plays) {
    if (!plays.count) return;
    Plays *own = make(sizeof plays);
    *own = plays;
    if (start_thread(play_thread, own)) return;
    drop(own);
    free(own);
}

/// Play one rule because the user wants to hear it. Another preview stops.
static void start_preview(Play play) {
    lock();
    play.preview = state.preview = ++state.last_preview;
    unlock();
    Plays plays = {};
    push(&plays, play);
    play_all(plays);
}

static void beep(void) {
    Plays plays = {};
    push(&plays, (Play){.sound = BEEP, .speed = 1.0, .count = 1, .volume = 100});
    play_all(plays);
}

/// Look for the voices of Windows again.
static DWORD WINAPI voices_thread(void *) {
    WaitForSingleObject(one_speech, INFINITE);
    bool good = update_voices();
    ReleaseMutex(one_speech);
    lock();
    if (good) state.engine.has_file = false; // ids can have other voices now
    state.found = good ? SEARCH_GOOD : SEARCH_BAD;
    unlock();
    return 0;
}
