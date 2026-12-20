# StageCue

![StageCue live backing track player](screenshot.png)

Native live backing track player for Linux / Omarchy built with C++ and Qt Quick.

StageCue is designed for playing tracks live on stage: **every track stops automatically when it finishes** so the next song never starts unexpectedly over a PA. Drop audio files directly into the window to build your setlist, drag rows to reorder on the fly, and drive everything from the keyboard.

## Features

- **Guaranteed Auto-Stop on End**: Playback always stops at the end of the current track and marks it as played (`✓`). Optionally cues the next track in stopped/standby state (`Cue next`) so you only press `Space` when ready.
- **Drag & Drop Setlist**: Drop one or multiple audio files (or folders) anywhere onto the window—or directly onto a slot in the playlist—to add them. Supports `MP3`, `WAV`, `FLAC`, `OGG`, `M4A`, `AAC`, `OPUS`, `AIFF`, and `WMA`.
- **Drag & Drop Reordering**: Grab `⋮⋮` on any track (or use `Ctrl+↑` / `Ctrl+↓`) to reorder your setlist, even while another track is playing.
- **Stage Lock**: Prevents accidental track switching, deletion, or clearing while a track is playing live (`L` to toggle).
- **Smooth Fade Out**: Press `F` for a musical 2.5-second fade out to stop.
- **Large Stage Timecode**: High-contrast remaining time display with a visual red alert during the final 15 seconds.
- **Omarchy Native**: Follows your Omarchy accent color, Hyprland window rounding, and system language live (`en`, `es`, `da`). Uses `xdg-desktop-portal` for file dialogs and saves your setlist atomically.

## Keyboard Shortcuts

| Key | Action |
| --- | --- |
| `Space` | Play / Pause current track |
| `S` / `Esc` | Stop and return to `00:00` |
| `F` | Smooth fade out (2.5 s) and stop |
| `↑` / `↓` (or `K` / `J`) | Select previous / next track |
| `Ctrl+↑` / `Ctrl+↓` | Reorder selected track in setlist |
| `O` / `Ctrl+O` | Add audio files via file picker |
| `M` | Mute / Unmute master output |
| `L` | Toggle Stage Lock |
| `Delete` | Remove selected track |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo setlist changes |
| `?` | Show or hide shortcut overlay |
| `Q` | Quit (asks confirmation if playing live) |

## Requirements

- `qmake6`, `make`, and a C++17 compiler (`base-devel`)
- `qt6-base`, `qt6-declarative`, `qt6-multimedia`, `qt6-svg`, `qt6-wayland`
- `ffmpeg` (for `ffprobe` track duration detection)
- `xdg-desktop-portal` (for native file picker dialogs)

On Arch / Omarchy:

```sh
sudo pacman -S --needed base-devel qt6-base qt6-declarative qt6-multimedia qt6-svg qt6-wayland ffmpeg xdg-desktop-portal
```

## Build, Test & Install

```sh
./bin/build      # Builds build/stagecue
./bin/test       # Runs the offscreen Qt Test suite (silent, no audio output)
./bin/install    # Builds and installs the Arch package into the app launcher
```

You can also launch StageCue with audio files from the terminal:

```sh
./build/stagecue track1.wav track2.mp3
```

## License

MIT — see [LICENSE](LICENSE).
