# Dota 2 audio reminder

Reads the game clock from Dota 2 and plays audio reminders. A window edits the reminders. No overlay, no screen reading.
Windows only, written in C (C23) with the native Windows API, no libraries. Only `.c` files, no `.h` files.
It needs clang 19 or newer (`#embed` puts the assets in the exe) and the Windows SDK of the Visual Studio C++ tools.
It was a Rust app, then a Blood app before. The Blood version is in `../dota-2-reminder-audio-only-blood`.

## Files
Code is in `src`, pictures and texts in `assets` (all inside the exe). The compiler gets only `src/main.c`, every file includes the `.c` files it needs (`#pragma once`), and all functions are `static`. The exe needs no other files and works in any folder. Everything the user or the app changes is in `%APPDATA%\Dota2Reminder`: `reminders`, `TTS_options.txt`, `last_hero.txt`, `volume.txt`.
- `src/main.c`: start. `--setup` and `--voices` are for the .bat files. `src/prepare.c`: makes `%APPDATA%\Dota2Reminder` at the first start and copies the files that older versions had next to the exe.
- `src/win.c`: small helpers for memory, lists (`push`, `drop`), text, files and Windows. `root` is `%APPDATA%\Dota2Reminder`. Text is UTF-8, `wide` and `narrow` change it for Windows.
- `src/rules.c`: reads one line of a reminder file, and `TTS_options.txt`. `src/json.c`: reads the JSON of Dota.
- `src/engine.c`: game clock and reminders. All its functions get the time as a parameter, so tests need no waiting. `src/server.c`: local server on port 44444 that gets data from Dota, and the thread that counts the seconds.
- `src/sound.c`: beeps (`PlaySoundW`), speech (SAPI), and the `state` that all threads share (`lock`, `unlock`). `src/voices.c`: installed voices and `TTS_options.txt`.
- `src/file.c`: edits the lines of a reminder file and keeps all other lines.
- `src/gui.c`: the window (Win32, no GUI library): choose hero, add, edit, duplicate, delete, enable, disable reminders, mute, choose default TTS, show the clock.
- `src/draw.c`: colors (dark blue, teal, gold, like Oracle), fonts, reading the .png files (WIC, part of Windows), and drawing in a bitmap. All text is Consolas, loaded from Windows by name. Do not add the font file: its license prohibits it.
- `src/setup.c`: Dota config, launch option check, autostart (registry key `Run` of the user).
- `src/assets.c`: puts the files of `assets` and the Dota config in the exe with `#embed`.
- `assets/banner_day.png`, `banner_night.png`: picture on top of the window, own drawing, follows day and night of the game, night if no match. It has an orrery that works as a clock: `planets.png` are its planets, inner = hour, middle = minute, outer = second of the PC time, 12 at the top. It has 16 rows, each moved by 1/4 pixel, because pictures are drawn on whole pixels and the seconds would wiggle. `checked.png`, `unchecked.png`: checkbox of a rule, `mixed.png`: box in the header if only some rules are on. `digits.png`: glowing Consolas digits of the game clock. `sun.png`, `moon.png`: day and night. `icons.png`: icons of the buttons.
- `reminders/<hero>.txt`: reminders of one hero. `reminders/default.txt`: heroes without a file. The user edits the ones in `%APPDATA%`. The folder in the project is only copied at the first start.
- `assets/default.txt`: made if there is no `default.txt`. It has no voice, because voices are different on every computer.
- `assets/heroes.txt`: names for the hero list. `last_hero.txt`: hero chosen last time, `volume.txt`: volume 0 to 100.
- `TTS_options.txt`: installed voices with ids. The first start makes it. `tts_options.bat` fills it, old ids stay the same. The button beside Default TTS does the same and updates all TTS lists.
- `gamestate_integration_runes.cfg`: tells Dota to send data about every 0.1 seconds (`heartbeat`). With heartbeat 1.0 a message came every 1.07 seconds, not when the clock changed (measured), so our clock needed up to 15 seconds to become exact. It is inside the exe, `setup.bat` writes it to the Dota folder.
- `build.bat`: makes `Dota2Reminder.exe` in the project folder. It looks for clang in `%ProgramFiles%\LLVM\bin`, then in PATH. It also makes a small resource file in `%TEMP%` for the icon and the name of the app. The exe is not in git.
- `icon.ico`: icon of the window and the exe, own drawing: orrery like the one of Oracle, moon crescent at the bottom left of the sun, outer ring with red gems. The gap at the top of the ring belongs to the design, it is not broken. After changing it, run `build.bat`.
- `icon.svg`: animated version of the icon for browsers and the README.
- `README.md`: how to use the app, for users. `screenshots`: its pictures.

## Test
- `test.bat`: times, rules, clock, file editing, setup, pictures. The tests are in `src/tests.c` and use a folder in `%TEMP%`. To find memory errors, add `-fsanitize=address,undefined` to the clang command (it needs the folder of `clang_rt.asan_dynamic-x86_64.dll` in PATH).
- Style: 4 spaces, lines up to 120 letters.
- To see messages and errors, start the exe in a terminal.
- `REMINDER_PORT=44555` starts the app on another port, to send it fake Dota data while the real app runs. Also set `APPDATA` to another folder for that, so tests do not change files of the user.

## How it works
- One reminder line is called a rule.
- Sun or moon beside the game clock comes from Dota (`daytime`, `nightstalker_night` in `map`). Never count minutes for it: Night Stalker, Luna, Phoenix and Dawnbreaker change day and night. Not tested yet: if Dota sends Dawnbreaker's 6 seconds of day in `daytime`.
- A rule that plays glows gold in the table for 4 seconds: the engine puts it in the list `fired`, the window takes it out. It glows also while muted.
- The checkbox of a rule turns it on or off, the box in the header does it for all. It needs "Save and apply", like all changes.
- Low CPU, because Dota needs it: the window has one timer, `tick()` in `gui.c`, 4 times per second. It draws only what changed (`redraw` marks a part of the window, `paint` draws it), and nothing while the window is minimized or covered by one other window, like Dota (`is_covered`).
- Dota sends the clock up to 0.6 seconds late, and about once per minute it sends nothing for 11 seconds while the game goes on, then first one old clock (measured in a real match, our server is not the cause). So `clock_thread()` in `server.c` counts the seconds itself and plays the rules, and every message of Dota corrects it (`set_clock`), except old ones. Dota sends only whole seconds, so the first message after a new second makes our clock exact. It cuts off the decimals: -49.5 comes as -49, and 0 comes for 2 seconds, from -1 to 1 (`lowest`, `highest`). It stops while the game is paused, or if Dota repeats the same clock. After 15 seconds without data (45 while paused) the match counts as over.
- The server sleeps until Dota sends data.
- Disabled rules and rules that will not play again in this match (`is_ended`) are dim.
- The table shows the columns in another order than the file (`SHOWN` in `gui.c`, `COLUMNS` in `rules.c`), and calls the `voice` column TTS. The file format did not change.
- Dota sends only `map` (clock, match id, game state). The user chooses the hero in the window.
- File name is the hero name in small letters, with `_` for spaces: Shadow Fiend is `shadow_fiend.txt`.
- No hero file: `default.txt` is used. The first save in the window makes the hero file as a copy of it.
- File is loaded at match start or when another hero is chosen. A changed file is loaded again with the next Dota data, no restart.
- Changes in the window are kept in the table until "Save and apply" writes the file. Undo and Redo (Ctrl+Z, Ctrl+Y) also work after saving, until another hero is chosen.
- The window only edits the text files. It keeps comments and other lines as they are.
- A disabled reminder is a row with `//` in front and at least 6 `|`, so other comments are not shown. The window shows it in gray.
- Cells are edited in the table: one click or Enter opens a field over the cell (`cell_edit`). Rows can be dragged. Duplicate and Delete are icons beside the table. Delete asks first.
- The Play icon after the reminder reads its text once, without `count` (`play_row` in `gui.c`, `start_preview` in `sound.c`). Every preview has a number, reminders of the match have 0: so Stop, a click on another Play or a change of the table stops only the preview. It never makes a row glow.
- Text fields and the open list are controls of Windows, all other parts are drawn.
- The window keeps everything in the global `app`. Windows can call `window_proc` again from inside of its functions: `app.busy` is true then and the message goes to Windows only. So message boxes open only after the work is done: set `app.question`, `end_work` opens the box, `use_answer` handles the answer.
- Every group of rules that plays gets its own thread (`play_thread`). `one_sound` and `one_speech` let only one sound and one text play at a time. `CoIncrementMTAUsage` in `main.c` lets all threads use COM.
- A line in `win.c` gives message boxes and lists the modern look (manifest). The exe does not say that it knows about DPI, so Windows scales the window.
- Add makes a row without text below the selected one. A row without text is always disabled, it turns on when it gets a text.
- Mute silences everything at once, also a text that is being spoken, and is not saved. The volume bar beside it changes beeps and speech, from the next one on. 100 = as loud as the files and voices are.
- Closing the window stops the app. It uses `TerminateProcess`, because `ExitProcess` hung while a text was spoken.
- Restart Dota after changing the config.
- "Clock is 0 seconds." at 0:00 is in the code, to check sync. All other reminders are in the files.

## Reminder file format
```
// comment
/* comment block */
TTS: 1

reminder     | start | end | interval  | reading speed | count | voice |
[beep]       | 00:00 | inf | 00:15     |               |       |       |
ping runes   | 00:00 | inf | 02:00     | x2            |       | 2     |
```
- `[beep]` and `[ping]` = sound. All other text is spoken. Quotes around the text of old files are ignored.
- Rules of the same second play one after another, top row first (`play_all`).
- Empty start = 00:00, end = inf, interval = once, speed = x1, count = 1.
- `count`: how many times in a row the text or sound plays each time, 1 to 20.
- Bad line is skipped, and the app says so. A text of 1000 bytes or more is a bad line too (`RULE_TEXT`).
- `TTS:` is the voice of the whole file: id from `TTS_options.txt` or full voice name. Wrong name = Windows default voice.
- Speech uses SAPI directly. `voices.c` looks also in `Speech_OneCore`, where Windows 10 has more voices.
- `voice` is the voice id of one row. Empty = voice of the `TTS:` line. Unknown id = bad line.

## Rules
- Simple code, basic features.
- Do not change reminder lines in `reminders/` unless the user asks.
