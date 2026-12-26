# Dos-Music-Player
Dos-music-player is an audio/music player inspired by MPX Play and Windows Media Player, built entirely from scratch in C++, compiled with DJGPP, and with the help of Google Gemini for classic MS-DOS environments. It brings a modern, Windows-like GUI experience into a pure 80x25 text-mode terminal. Yes, I know that the whole program is made with the help of AI. Because I'm not good at coding at this level, I only know how to design the user interface, and I love a DOS and retro-futuristic aesthetic.

Main Screen with debug visualizer, running under DOSBox

![Main Screen, running under DOSBox](screenshots/Main_view_with_visualizer_1.png)

Main Screen with Bars visualizer, running under DOSBox

![Main Screen with bars visualizer, running under DOSBox](screenshots/Main_view_with_visualizer_2.png)

Main Screen with VU Meter visualizer, running under DOSBox

![Main Screen with vu meter visualizer, running under DOSBox](screenshots/Main_view_with_visualizer_3.png)

Menus preview

![Menus](screenshots/file_menu.png)  .  ![Menus](screenshots/audio_menu.png)  .  ![Menus](screenshots/visual_menu.png)

# What's new since v2.0

These changes are in the source code here. The v2.0 release download does not have them yet. They were tested in DOSBox-X only, not on real hardware yet.

 - **Graphics modes:** the player also runs in VGA and VESA graphics modes, with the mouse (`/G` or `/G:103`). Letters keep their real 8x16 shape, so bigger modes fit more text: 100x37 at 800x600, 128x48 at 1024x768. The lists get longer and the song names wider.
 - **Bigger text modes:** the player fills the whole screen in text modes from 80x28 to 132x60, with longer lists. Set the mode in DOS first, or choose it with `/T:80x50`; DOS gets its own mode back at the end. 80x25 looks the same as before.
 - **Smoother visualizers:** the bars follow the sound at the play position instead of jumping a few times a second.
 - **ESP-Companion processing (experimental):** an ESP32 on the parallel port can decode the MP3 for a slow PC. See below.
 - **Several songs at once:** `MUSIC *.MP3 MIX.M3U` plays them one after another.
 - Fixed: 16-bit mono files were silent on the Sound Blaster 16.
 - Fixed: 8, 11 and 12 kHz MP3s showed the wrong length and speed.
 - Fixed: WAV files skipped ahead after a seek or Stop.
 - Fixed: mouse clicks could be ignored, depending on how the program was compiled.

File menu in graphics mode 103h (800x600, 256 colours), running under DOSBox-X

![File menu in a graphics mode](screenshots/graphics_mode_file_menu.png)

Playlist in 80x50 text mode, running under DOSBox-X

![Playlist in 80x50 text mode](screenshots/text_mode_80x50_playlist.png)

# Command Line

| Command | What it does |
| :--- | :--- |
| `MUSIC SONG.MP3` | Play one song |
| `MUSIC *.MP3 MIX.M3U` | Play several, one after another |
| `/G` | Run in the best standard graphics mode |
| `/G:103` | Run in that graphics mode (hex number) |
| `/T:80x50` | Run in that text mode: 80x28, 80x30, 80x43, 80x50, 80x60, 132x25, 132x28, 132x30, 132x43, 132x50 or 132x60, if the video card has it (132x28 and 132x30 are not tested yet). `/T` alone is 80x50 |
| `/T:10A` | Run in that text mode (hex number) |
| `/486` | Convert MP3 to WAV first, for slow PCs |
| `/ESP` | Let the ESP32 companion decode the MP3 |
| `/SPEAKER` | Play through the PC speaker |
| `/RATE n` | Output sample rate, for example `/RATE 22050` |
| `/?` | Show this help |

# ESP-Companion processing (experimental)

A 486 is too slow to decode most MP3s in real time. With this option in the File menu, the PC sends the MP3 over the parallel port to an ESP32-S3. The ESP32 decodes it and sends the sound back, and the PC plays it through its own Sound Blaster.

 - It needs the ESP32 Companion firmware and its DOS drivers (ESPTSR and ESPLPT). These are a separate project and are not published yet.
 - Without them, the player decodes the MP3 by itself as before.
 - It works with a Sound Blaster only, not with the PC speaker.
 - So far it was tested with a simulated ESP32, not with the real one.

![ESP-Companion processing](screenshots/esp_companion.png)

# Keyboard Shortcuts

| Action | Shortcut Key(s) |
| :--- | :--- |
| **GLOBAL & PLAYER VIEW** | |
| Play / Pause | `Spacebar` |
| Stop (Rewind to start & pause) | `X` / `x` |
| Seek Forward 5 seconds | `F` / `f` or `Right Arrow` |
| Seek Backward 5 seconds | `B` / `b` or `Left Arrow` |
| Volume Up by 5% | `+` / `=` or `Up Arrow` |
| Volume Down by 5% | `-` / `_` or `Down Arrow` |
| Toggle Loop Mode | `L` / `l` |
| Play Previous Track in Queue | `Shift` + `Left Arrow` |
| Play Next Track in Queue | `Shift` + `Right Arrow` |
| Close Menu / Exit to DOS | `Esc` |
| Exit to DOS (when menus closed) | `Q` / `q` |
| **FILE BROWSER VIEW** | |
| Cycle Focus (Address/Search/List) | `Tab` |
| Scroll File List / Folder History | `Up Arrow` / `Down Arrow` |
| Move Cursor in Text Inputs | `Left Arrow` / `Right Arrow` |
| Delete Character in Inputs | `Backspace` |
| Open Folder / Play File / Confirm | `Enter` |
| **PLAYLIST VIEW** | |
| Scroll Queue / Select Tracks | `Up Arrow` / `Down Arrow` |
| Play Highlighted Track | `Enter` |
| Remove Track from Queue | `Delete` (`Del`) |
| **MEDIA INFO VIEW** | |
| Scroll ID3 Tags & Metadata | `Up Arrow` / `Down Arrow` |

> **Note on Settings:** The Settings menus are heavily mouse-driven for toggling visual states and theme colors. Please use the **Mouse** to interact with the Settings tabs.

# Features

Core Playback Engine

 - Dual-format audio support for MP3 (MPEG Audio) streaming and native WAV (Uncompressed PCM) playback.

 - Hardware-level Sound Blaster routing with support for SB16 and SB Pro 2.0 DSPs.

 - Motherboard PC Speaker overdrive engine using custom PWM timing for systems without dedicated sound cards.

 - 486 Transcoder Cache to dynamically decode MP3s into WAV files for playback on slower legacy CPUs.

 - Global playback controls including play, pause, stop, 5-second seeking, looping, and volume adjustment.

Custom VRAM Interface

 - Custom graphical window manager running natively in standard DOS 80x25 text mode.

 - Full mouse support for interacting with tabs, drop-down menus, and scrollbars.

 - Customizable UI themes with adjustable background, foreground, selection, and critical colors.
 
 - Toggleable ANSI and Extended ASCII drawing modes for maximum hardware compatibility.

Audio Visualization & Telemetry

 - Real-time "Frequency Bars" visualizer powered by live Fast Fourier Transform (FFT) math.

 - Dynamic VU Meter with customizable peak falloff speeds and multi-color warning zones.

 - Hardware Subsystem Telemetry dashboard displaying live IRQ hits, DMA buffer states, frame counts, and active sample rates.

Media & Queue Management

 - Integrated File Browser with directory navigation, text-based search filtering, and quick drive selection.

 - Comprehensive M3U playlist support allowing users to create, load, save, and modify track queues.

 - Advanced Media Info view with extensive ID3 tag parsing for Artist, Title, Album, Year, Genre, BPM, Composer, and Encoding data.


# Settings page

Audio Settings

![Settings](screenshots/audio_settings.png)

Graphics settings with theme settings

![Settings](screenshots/graphics_setting.png)

Visual settings

![Settings](screenshots/visual_settings.png)

Other settings will be available in the later versions

![Settings](screenshots/other_settings.png)

Display settings will be available in the later versions


## Some preview screenshots with different theme setting applied

![Settings](screenshots/graphics_settings_with_theme_applied.png)

Compatibility Ansi-only Mode

![ansi_mode](screenshots/ansi_mode2.png)

## Supported File Types

* **Audio:** `.mp3` (MPEG Audio), `.wav` (Uncompressed PCM)
* **Playlists:** `.m3u` (MP3 URL Playlists)

## Known Issues (v1.0)

1. **UI Flicker** users on slower systems (or running under heavy emulation) may notice slight flickering in the UI when moving the mouse or hovering over buttons. This is a known limitation caused by the heavy CPU load of the real-time Fast Fourier Transform (FFT) audio math competing with the custom VRAM window manager for processor cycles. This is also caused due to inefficient hover graphics processing.

2. **Slight Pitch Shift on Sound Blaster Pro 2.0 (Emulated)**
   When running the player under modern DOS emulators (like SBEMU) in strict Sound Blaster Pro 2.0 mode, audio may play at a slightly higher pitch (approx. 3-5% faster). This is caused by a mathematical conflict between how the original SB Pro hardware derived sample rates from its internal 1MHz crystal, and how modern emulators attempt to forcefully correct legacy Time Constants. 
   > **Workaround:** This issue does not affect real bare-metal DOS hardware, nor does it affect users running in Sound Blaster 16 mode.

## Building

Compile with [DJGPP](https://www.delorie.com/djgpp/). Keep `music.cpp`, `minimp3.h`, `GFXTEXT.H` and `ESPCOMP.H` in the same folder:

```
gcc -O2 -march=i486 -std=gnu++98 -fno-toplevel-reorder -fno-strict-aliasing music.cpp -o music.exe
```

`-fno-toplevel-reorder` is needed: the sound interrupt code is locked in memory by its position in the program.

## System Requirements
Recommended (Real-Time MP3 Streaming & Visualizers)
For flawless 44.1kHz stereo MP3 decoding while running the FFT visualizer and VRAM UI simultaneously:

 - OS: MS-DOS 5.0+, FreeDOS, or modern emulators (DOSBox, DOSBox-X, PCem)

 - CPU: Intel Pentium-1 90 MHz or faster (or equivalent AMD/Cyrix)

 - RAM: 8 MB

 - Audio: Sound Blaster 16 or 100% compatible

 - Video: VGA Compatible Graphics Card

 - Input: Microsoft Compatible Mouse (Serial or PS/2) and Standard Keyboard

## Absolute Minimum System Requirements
Using 486 Transcoder Mode
native .wav files, or using the internal Transcoder Cache to pre-convert MP3s before playback:

 - OS: MS-DOS 5.0+ with a DPMI host (CWSDPMI)

 - CPU: Intel 486 DX2-66 (A math coprocessor is highly recommended) (use -486 flag at command line to get proper playback)

 - RAM: 7 MB

 - Audio: PC Speaker (use -speaker flag at command line for that)

 - Video: VGA or MDA (Monochrome Display Adapter)
   
 - Input: Standard Keyboard [Mouse is required for changing settings, otherwise, use config.txt to edit settings]

# Tested on
[current source]

DOSBox-X only

[version 2.0]

DOS 6.22 on Real Hardware with SB16 (Intel i486, 16MB Ram, 2GB CF Card Storage)

DOS 6.22 on Real Hardware with sbemu (SB16) driver (AMD Ryzen 3200g, 16GB Ram)

DOS 6.22 on Real Hardware with sbemu (SB16) driver (Intel Core 2 Quad Q9550, 4GB Ram)

DOS version 7.10 on DOSBox-X (Various CPUs, 16MB Ram)

[version 1.0]

DOS 6.22 on Real Hardware with sbemu (SB16) driver (AMD Ryzen 3200g)

DOS version 7.10 on DOSBox-X (Various CPUs, 16MB Ram)
