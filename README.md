# Spindle: a custom interface for the FiiO Snowsky Disc

Spindle is an open source music player interface (custom UI) for the FiiO Snowsky Disc, made for its round touchscreen. It plays music, podcasts and audiobooks, shows covers across the whole screen, and has a text-only focus mode. Written in C with [LVGL](https://lvgl.io).

A spindle is the pin in the middle of a turntable that the record turns around.

![Player, album covers, library and focus mode of Spindle on the round Snowsky Disc screen](docs/screens.png)

> **Prototype.** It runs in a web browser today. It does not run on the player yet, so there is nothing to install on a Disc.

## What it does

- **Player** with the cover across the whole screen and colours taken from it. Turn the rim to move through the song.
- **Albums** you flip through like records.
- **Podcasts and audiobooks** in their own places. They remember where you stopped and have playback speed.
- **Focus mode:** white on black, words and one moving line, no covers or icons.
- **Battery:** percent next to the clock in quick settings, a note when it runs low, and a charging sign.
- Playlists, Favourites, Up next, shuffle, repeat, equalizer, sleep timer, and a letter jump for long lists.

## Works well with Music

[![Music, a music, podcast and audiobook player for Linux](https://raw.githubusercontent.com/stephankirchhoff/music/main/docs/library.png)](https://github.com/stephankirchhoff/music)

**[Music](https://github.com/stephankirchhoff/music)** is the sister project: a free music, podcast and audiobook player for Linux that also looks after your library. Use it to fix tags and covers, rip CDs to FLAC and build playlists. Both use the same setup, so one library works in both:

- `Podcasts` and `Audiobooks` folders are kept apart from your music.
- Titles, artists and covers come from the files themselves.
- Playlists are plain `.m3u8` files with relative paths.

**[Get Music for Linux](https://github.com/stephankirchhoff/music#install)**

## Try it

You need `git`, `python3` and [Emscripten](https://emscripten.org) (Fedora or Nobara: `sudo dnf install emscripten`).

```
bash build.sh
python3 -m http.server -d build 8000
```

Open http://localhost:8000. It starts with a made-up demo library. "Load my music folder" reads your own MP3, FLAC, M4A, M4B, OGG and WAV files. They stay in your browser, nothing is uploaded.

## Controls

| Do this | To |
|---|---|
| Turn the rim | Move through the song |
| Tap the cover | Show only the cover (focus mode: play or pause) |
| Double tap | Add to Favourites |
| Swipe sideways | Next or previous song |
| Swipe up | Up next, shuffle, repeat |
| Swipe down | Quick settings |
| Swipe in from the left edge | Go back |

## Folders

| Folder | What is in it |
|---|---|
| `core/` | The interface (`ui.c`), library and queue (`model.c`). Knows nothing about the browser. |
| `web/` | The browser version: screen, files, covers and sound |
| `fonts/` | Text and icons as LVGL fonts, made by `tools/fonts.sh` |

## Next

Run it on the real player, alongside [discfw](https://github.com/olegantonyan/discfw), by writing the `plat_*` functions listed in `core/model.h` for the Disc's screen, buttons and sound.

## Licence

Copyright (C) 2026 Stephan Kirchhoff. [GPL-3.0-or-later](LICENSE).

| Part | Licence |
|---|---|
| LVGL, fetched when building | [MIT](licenses/LVGL-MIT.txt) |
| Instrument Sans | [SIL Open Font License 1.1](licenses/InstrumentSans-OFL.txt) |
| Phosphor Icons | [MIT](licenses/Phosphor-MIT.txt) |

The demo songs, artists, podcasts, books and covers are made up and part of this project.

This is an independent project. It is not affiliated with or endorsed by FiiO. FiiO and Snowsky are names of their owner. This repository contains no FiiO firmware.
