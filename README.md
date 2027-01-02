# Neko Project II 0.86 kai
Jun 12, 2026<br>

NP2kai is a PC-9801 series emulator<br>

![](https://img.shields.io/github/tag/AZO234/NP2kai.svg)

[![BuyMeACoffee](https://img.shields.io/badge/-Buy%20Me%20a%20Coffee-ffdd00?style=flat-square&logo=buymeacoffee&logoColor=black)](https://buymeacoffee.com/azo234)

## Source layout

The emulator lives in [src/](src/). Start with [pccore.c](src/core/pccore.c)
for machine initialization or [src/cpu/](src/cpu/) for the CPU implementations.

- [platform/avalonia/](platform/avalonia/) contains the desktop controls, windows and C# bindings.
- [platform/sdl/](platform/sdl/) contains the SDL3 host, video renderer and input handlers.
  The standalone SDL frontend uses [menu/](platform/sdl/menu/) for its on-screen menus.
  [windows/](platform/sdl/windows/) and [unix/](platform/sdl/unix/) hold the platform entry points.
- [platform/shared/](platform/shared/) contains audio playback, timers, threading and wait queues
  used by both native frontends, plus the application icon shared by Avalonia and Win32.
- [platform/win32/](platform/win32/) contains the legacy Win32 frontend and its Visual Studio projects.

For Windows with Avalonia, start with the [Visual Studio solution](#avalonia-desktop). See [third_party/](third_party/) for optional dependencies.

## Build and install

The CMake targets require a C and C++ toolchain, CMake 3.15 or newer, Git,
pkg-config, libpng and SDL3 3.2 or newer. Install the development packages and
make their CMake configuration files available to the toolchain. SDL3 uses
the zlib license. Include the relevant notices when distributing dependencies.

### Win32

With MSVC, CMake selects the native Win32 frontend. Install the Windows SDK,
ATL and vcpkg. CMake uses an explicit toolchain first, then checks
`VCPKG_ROOT`, then looks for vcpkg in the Visual Studio developer environment.
On first configure, vcpkg installs SDL3 and libpng from `vcpkg.json`.
If you previously configured in classic mode, use **Delete Cache and Reconfigure**
in Visual Studio to switch to manifest mode.
The default IA-32 target is `NP21kai_windows`. Set `BUILD_I286=ON` for
`NP2kai_windows` and `BUILD_DLL=OFF` to skip the DLL targets.

For the Visual Studio projects, use a modern MSVC toolset. Add the directory
containing `SDL3/SDL.h` to the include path and the directory containing
`SDL3.lib` to the library path. For a shared build, put the matching `SDL3.dll`
beside the executable or on the DLL search path.

### SDL3 desktop

Install SDL3_ttf in addition to the common dependencies. From the repository
root, use a non-MSVC toolchain on Linux, macOS or Windows with MinGW.

```sh
cmake -S . -B build -DBUILD_SDL=ON
cmake --build build
cmake --install build
```

The default executable is `sdlnp21kai`. Set `BUILD_I286=ON` for `sdlnp2kai`.
Press F11 or the middle mouse button to open the emulator menu.

### Avalonia desktop

For Windows x64, install Visual Studio 2026 with **Desktop development with C++**
(MSVC v145, Windows SDK and vcpkg), **.NET desktop development** and .NET 10.

1. Open [NP2zero.slnx](NP2zero.slnx).
2. Choose **Debug | x64** or **Release | x64**. Set **NP2.Desktop** as the startup project.
3. Press **F5**. The desktop launch profile enables managed and native debugging.
   To build only the native DLL, right-click **NP2.Core** and choose **Build**.

[NP2.Core](platform/sdl/windows/NP2.Core.vcxproj) builds the IA-32 emulator
as an x64 DLL with MSBuild and MSVC. It uses the bundled vcpkg or the
installation selected by `VCPKG_ROOT`. The first build downloads dependencies
from [vcpkg.json](vcpkg.json), including SDL3_ttf via the `desktop` feature.
vcpkg may use CMake to build dependencies. The solution needs no MSYS2 setup.

The C# project copies `np2_host.dll`, its PDB and runtime DLLs to the build
and publish directories. Dependency notices go under `LICENSES/vcpkg`.
When adding shared sources or changing feature flags, update the native project,
[NP2.Core.props](platform/sdl/windows/NP2.Core.props) and the corresponding
`np2_host` source lists and definitions in [CMakeLists.txt](CMakeLists.txt).

The Windows application starts the machine in the main window. F11 opens
the menu and Alt+Enter toggles fullscreen. Middle-click the display to
capture the mouse. Middle-click again to release it.
**Emulate > Pause** preserves the current frame and adds `[PAUSED]` to
the title. **Reset** keeps the current pause state.

You can also start the desktop with a configuration and disk images:

```powershell
NP2.Desktop.exe -f -i "D:\PC98\game.npcfg" "D:\PC98\boot.d88" "D:\PC98\disc.iso"
```

`-f` starts in fullscreen. Use `-i path`, `-ipath`, `-c path` or
`--config path` for one configuration, or pass the configuration file
by itself. Windows also accepts `/f` and `/i`. Images go to matching
drives in order. A successfully restored session keeps its own disks
and ignores the images on the command line.

**Screen > Window size** offers eight scales from 0.5× to 4×. At 1×,
each guest pixel occupies one display pixel on Windows. Large windows
shrink to fit the monitor. Under **Configure... > Screen > Display**, enable
**Remember window size** to restore the scale when you reopen the
configuration. On Windows, **Allow resizing** lets
you drag a window edge. The desktop remembers that custom size until you
choose another scale. Fullscreen and maximized sizes are excluded.

**Configure... > Screen > Filters** edits up to three profiles, each with up to
three filters. Choose the active profile, enable filtering and check the
stages you want. The desktop applies them from top to bottom when you
save. **Cancel** discards edits to all profiles. For smoothing, smaller
sample counts reduce the work per frame.

On Windows, **Screen > Window options** lets you hide the menu bar or
switch to a borderless window. Press **F11** to show the menu, then
choose **Screen > Window options > Standard** to restore the frame.
To drag a borderless window by its display, release the mouse and leave
**Allow input without mouse capture** off under **Configure... > Mouse**.

Under **Configure... > Screen > Display**, **Remember window position**
is on by default. Each configuration keeps
the position of the normal window when you move it. If the saved monitor
is missing, the window opens on the primary display. **Snap to screen
edges** aligns the window with the monitor's work area as you drag it.
**Always on top** keeps the emulator above other windows.
**Center window** moves a normal window to the middle of its current monitor.

Turn off **Other > Run in background** to pause when you switch to
another application. Returning to the emulator preserves a manual pause.
To keep the guest running silently, leave background execution on and
turn off **Background sound**. With a separate SDL display, either the
display or the control window can keep the emulator active.

The **Other** menu also opens auxiliary windows. They stay active
alongside the emulator. Each configuration remembers which windows were
open and where you placed them. If a monitor is missing, the windows
open near the emulator.

- **Soft keyboard** sends PC-98 keystrokes. Hold the pointer down to hold
  a key. Releasing the pointer, switching windows or pausing releases the key.
- **Key display** shows FM and PSG activity or the 16 MIDI output channels.
  Choose **FM** or **MIDI** at the top of the window.
- **Memory map** (IA-32 only) shows the first 16 MiB of physical memory in
  4 KiB blocks. It refreshes four times a second and skips page tables
  that would require reading a device.
- **Tool window** lets you open or eject floppy images, pause, reset and
  exit. The lights show floppy and hard disk or CD activity. Each drive
  remembers eight recent images by default, even when the window is closed.
  Set `TWNDHIST` in the main configuration section to choose a limit from
  1 to 64. Selecting an image mounts it. History alone never mounts a disk.

Choose **Skin > Open skin...** in the tool window to load a local Win32
skin (`.ini` or `.txt`). Keep the BMP named by `MAIN` in the skin folder
or a subfolder. The desktop reads the `[ToolWindow]` layout, font, buttons
and activity lights. Drives without a full set of controls get a standard
row below the artwork. The menu lists the last four skins. Choose
**Skin > Default** to restore the standard layout.

The desktop stores window settings in `[NP2 tool]`, `[Soft Keyboard]`,
`[Key Display]` and `[Memory Map]`. Relative skin and history paths start
in the configuration folder. Saving a copy in another folder preserves
the original file locations.

Under **Configure... > Keyboard**, F12 defaults to **Mouse capture**
(`F12_COPY=0`, as in Win32). Select **None** to leave F12 unassigned.
**No wait (hold)** runs at full speed until you release F12. **No wait
(toggle)** switches the Screen menu setting. **WAB relay switch** switches
between PC-98 and accelerator video when a Cirrus board is active.

**Intercept system shortcuts** sends supported shortcuts to the guest
while the display has focus. F11 opens the menu and releases the keyboard.
With interception enabled, Ctrl+Alt+Scroll Lock sends Ctrl+Alt+Del to the
guest. Some shortcuts remain reserved by the operating system.
On Windows, **Configure... > Mouse > Use raw input** reads relative
movement directly while the mouse is captured. If raw input is unavailable
or the device reports absolute positions, the desktop uses cursor movement.
Reload the configuration after changing these input options.

**Emulate > Load VM config...** opens a desktop configuration
(`.npcfg` or `.cfg`). The file must use UTF-8 and contain the section
for your build: `[NekoProject21kai]` for IA-32 or `[NekoProjectIIkai]`
for the 16-bit core. The desktop checks the file before restarting.
Only open configurations you trust, as they can enable shared folders.
**Other > Help...** opens a quick reference without leaving the emulator.

The desktop uses `np2title` for the window title. A profile with
`READONLY=true` shows **[Read-only]** in the title. **Apply** keeps edits
in memory. Choose **Emulate > Save VM config...** and a new filename to
make a writable copy. Reload that copy to apply hardware changes.

The two speed menus read up to eight CPU multipliers from `CPUMMENU` and
nine speed percentages from `CPUSMENU`. Separate entries with commas;
zero ends the list. Under **Configure... > System**, enable confirmation
before resetting, switching configurations or quitting.

Open **Configure... > Joystick** to swap buttons 1 and 2 or repeat
presses while you hold a button. For repeated clicks, open
**Configure... > Mouse**. These changes apply when you resume.

Under **Configure... > System**, you can run startup tests (ITF) or
speed up the memory test. Both settings take effect on the next reset.
All five settings are saved to the active configuration.

**Other > Shortcut key** controls Alt+Enter and Alt+F4. Both are on by
default. **Actions > Send Ctrl+Alt+Del** sends the keys to the PC-98.
**Paste Clipboard Text** types the clipboard into the guest. Choose
**Stop Pasting** to cancel. ASCII and half-width kana work by default.
For full-width Japanese text, select **BASIC** or **DOS** under
**Configure... > Keyboard > Kanji paste** to match the guest program.

**Actions > Copy Text V-RAM** copies the 80 × 25 text layer as Unicode,
preserving spaces and line breaks. **Copy PC-98 Screen** and **Copy WAB
Screen** copy the last frame drawn by each display at its original size,
without rotation or menus. An inactive display can show an older image.
If the selected display has yet to draw a frame, the clipboard stays unchanged.

Enable **Other > Allow drag and drop** to drop local disk images onto
the window. Images go to matching drives in order, skipping disabled
drives. To use FDD3 or FDD4, enable them under **Configure... > System**
and reload the configuration. Hard disk changes take effect on reset.
Hold Shift while dropping images to reset after mounting them. Drop a VM configuration
by itself and confirm the restart to switch profiles.

Enable **List nearby images** under **Configure... > System** (`dirfdlst`)
to switch disks from the FDD menu. Opening the menu lists up to 20 files
with the mounted image's extension in the same folder, in numeric order.

**Other > Save BMP screenshot...** captures the original, unrotated frame
without menus or window borders. **Save screen as TXT...** reads the
80 × 25 text layer and saves it in Shift-JIS. Text drawn as graphics
doesn't appear in the file.

Under **Other**, choose **Start S98 log...** to log sound chip register
writes or **Start WAV recording...** to record 16-bit stereo audio.
WAV recording requires audio to be enabled. Only one recording can run
at a time. Pausing the emulator pauses recording. Use the same menu item
to stop and save the file. Switching profiles or quitting also stops
and saves the recording.

**Emulate > Configure...** pauses the machine. The dialog covers system
hardware, display, audio, input, MIDI, ports, networking and shared folders.
The available options depend on the native build. Closing the dialog
restores the previous pause state. **Screen > Screen settings...** opens
the Screen page directly. **Save** writes only changed keys. Window
preferences, frame interval, No wait, display sync, real palettes, video
filters and CPU timing controls take effect on save. Restart the emulator
or reload the configuration for hardware changes. **Cancel** discards edits.
The editor preserves other sections, standalone comments, line endings
and the optional UTF-8 BOM. Reload the configuration if it changes on disk.

**System** includes BIOS, D-segment RAM and bank memory (BMS) options.
The BMS port is hexadecimal. Each bank adds 128 KiB. **Screen** controls
wide graphics and PEGC plane mode. **Keyboard** sets the repeat delay
and interval in milliseconds. **Harddisk > IDE option...** can skip
data tracks during CD audio playback.

Under **Configure... > MIDI**, choose an input for MPU-PC98II or for each
S-MPU port. Windows lists WinMM devices by name. Linux lists raw MIDI
devices under `/dev/snd` and `/dev`. Choose **Refresh** after connecting
a device. S-MPU uses both inputs in native mode and only port A in
MPU-401 compatibility mode.

Under **Configure... > Ports**, choose **Capture printer output** or
**Enable JAST Sound**. They share the parallel port. After the guest
finishes printing, choose **Actions > Finish current print job...**.

- **Save PRN...** saves the original bytes in any mode. On Windows,
  **Print raw** sends those bytes to a compatible printer.
- Select **NEC PR201** or **Epson ESC/P** to match the guest printer
  driver. **Save PDF...** centers the 8 × 11 inch print area on A4 pages.
  On Windows, **Print pages** fits the rendered pages to the printer's
  printable area.

The renderer handles basic text, JIS characters, color and common bit
images. Japanese text needs an installed font with the matching glyphs.
ESC/P supports 24-pin user-defined characters, including superscripts
and subscripts, and both uncompressed and run-length encoded raster
graphics up to 360 dpi. It also accepts positioning units, vertical
positioning and page margins within the print area.
PR201 downloaded characters, 9-pin font definitions and ESC/P TIFF mode
aren't supported. If rendering fails, you can still save the PRN.
Rendering is limited to 100 pages, 500,000 characters and 100 million
dot positions per job.

**Cancel** keeps the job in memory, including when you cancel a profile
switch or a normal exit. Each job holds up to 64 MiB. If the buffer fills
up, you can save the partial file or discard it.

Under **Emulate > Configure... > System**, enable **Show the State menu**
to save or load slots 0–9. **Save on exit and resume next time** uses a
separate file. Both options take effect when you save the settings.
The desktop saves before a normal exit or a configuration switch. If you
cancel a restore or it fails, that session won't replace the resume file.

Each configuration path has its own folder under
`%LOCALAPPDATA%\NP2zero\States` on Windows. Hover over a save slot to see
its path. Files are named `np2.S00` through `np2.S09` and `np2.sav`.
Only load trusted states from a compatible build. States reference disk
images; they don't back up or roll back disk contents.

To share a folder with DOS, enable **Host Drive** and choose an existing
folder. Relative paths start in the configuration file's directory. The
guest can read files by default. Changing the folder clears the write and
delete permissions. After reloading the configuration, run
[`HOSTDRV.COM`](tools/np2tool/HOSTDRV.COM) in DOS with a free drive letter,
for example `HOSTDRV H` to mount the folder as `H:`.

Linux and macOS retain the separate SDL video window. To publish from a
separate SDL3 CMake build, use the `np2_avalonia` target. It passes the
prebuilt library via `NP2HostPath`. Supply the corresponding runtime libraries
in the publish directory.

```sh
cmake -S . -B build_sdl -DBUILD_SDL=ON
cmake --build build_sdl --target np2_avalonia
```

The published output includes the project license and notices from
[LICENSES/](LICENSES/), including the [Avalonia MIT license](LICENSES/LICENSE-AVALONIA.txt).
Include the notices for any additional runtime libraries you distribute.

## Native frontend API

The Visual Studio solution builds `np2_host.dll` as part of **NP2.Core**.
For SDL3 CMake builds, use `cmake --build build --target np2_host`.
That target follows `BUILD_I286`. Both expose the same host API without an
application entry point. The legacy Win32 projects remain separate.

[platform/sdl/host/np2_host.h](platform/sdl/host/np2_host.h) exposes a C API with
32-bit status codes. Call it serially on the main thread for one machine.
On Windows, `np2_host_open_embedded(path, child_hwnd)` borrows an Avalonia
child HWND until `np2_host_close()`. Keep the child alive throughout that
interval. The parent manages window size and fullscreen. SDL renders into
the child and handles keyboard, mouse, joystick and audio.

Use `np2_host_set_video_mode` and `np2_host_set_frame_pacing` for live
display changes. Use `np2_host_set_mouse_capture` to request capture and
`np2_host_set_menu_active` to suspend guest input during menu navigation.
While paused, call `np2_host_set_video_filter` with the enable flag,
zero-based profile index and 72 unsigned 32-bit values in INI order
(three profiles × three stages × eight values). Pass 72 as the count.
After stepping, `np2_host_take_shortcuts()` consumes pending desktop shortcuts.
Handle `NP2_HOST_CLOSE` through the normal close dialog so the user can
finish a print job or save the session before shutdown.
While paused, the device query remains available and a settings query with
a null path reads the current values without reloading the configuration.

With the emulator closed, `np2_host_read_settings(path, visit)` reports the
resolved configuration path, INI section, device name buffer capacity in
bytes and effective settings. Pass a null path to use the desktop defaults.
`np2_host_list_devices(kind, visit)` lists playback devices, joysticks,
MIDI inputs, MIDI outputs or MIDI modules. The visitor receives a key
and a display name. Joystick keys are zero-based indices.
Both queries call the visitor synchronously. Copy
the UTF-8 strings during each callback and wait for the query to return
before calling another host function.

1. Call `np2_host_open(NULL)` for the desktop defaults or pass a UTF-8 path
   to a readable configuration file. The file's directory is the initial
   BIOS directory. The caller manages menus, configuration writes and
   automatic resume files.
2. Call `np2_host_step()` from the GUI event loop. Each call pumps events
   and runs at most one frame. On `NP2_HOST_OK`, schedule another call.
   On `NP2_HOST_WAIT` while running, `np2_host_frame_delay_ms()` gives the
   suggested delay before the next call. Keep the GUI responsive during the wait.
3. Use `np2_host_set_paused(1)` to pause and `np2_host_set_paused(0)` to
   resume. Keep stepping while paused so the window can repaint and close.
   `np2_host_reset()` resets the machine and preserves the pause state.
   While paused, save to a private temporary file with `np2_host_save_state()`
   or call `np2_host_load_state(path, 0)`. On `NP2_HOST_DISK_CHANGED`,
   show the details from `np2_host_error()` and retry with 1 only if the
   user agrees.
4. On `NP2_HOST_EXIT`, stop scheduling calls and call `np2_host_close()`.
   You can also close directly. Closing twice is safe.

On `NP2_HOST_ERROR`, copy the UTF-8 text from `np2_host_error()` before
the next operation. If a selected device fails, close the session before
retrying. The library reports the failure to the GUI without opening a
dialog or substituting another device.

## Video output

The SDL desktop owns the window and passes it to the native C renderer in
[platform/sdl/video/np2_video.h](platform/sdl/video/np2_video.h). The renderer accepts
RGB565 and XRGB8888 frames. The screen menu can switch between windowed and
fullscreen display or rotate the image left or right. These changes reuse
the window and renderer. The Win32 frontend keeps Direct3D and DirectDraw.

| SDL configuration key | Meaning |
| --- | --- |
| `Fullscreen` | Set to `true` to start fullscreen. |
| `Rotation` | 0 for normal, 1 for 90° left, 2 for 90° right. |
| `SkpFrame` | 0 for automatic pacing, 1 to draw every frame, 2–255 to draw one frame per interval. Fixed intervals still advance audio and input on every emulated frame. |
| `s_NOWAIT` | Set to `true` to run without waiting for the frame clock. |
| `CPUSTABF` | Maximum number of late frames to catch up. Zero disables the stabilizer. |
| `ASYNCCPU` | Enable dynamic CPU clock adjustment. No wait suspends adjustment. |
| `ASYNCLVL` | Dynamic CPU priority, from 0 for timing stability to 100 for performance. |
| `DspClock` | Show CPU speed (1), frame rate (2), both (3), or neither (0) in the desktop title bar. |
| `calendar` | Use local time when true or the virtual calendar when false. |
| `CAL_VOFS` | Virtual calendar offset from local time in seconds at startup. |

## Native timing and threads

The SDL desktop uses a monotonic millisecond clock for waits. The core uses
the performance counter and its frequency for high-resolution timing. The
Windows frontend keeps its existing timer selection.

Under **Configure... > System**, **Dynamic CPU clock adjustment** lowers
the multiplier when frames run late and raises it up to the selected CPU
speed when there is time to spare. **CPU clock stabilizer** lets the
emulator catch up after a delay. **Other > Show CPU clock** and
**Show frame rate** report emulated MHz and rendered frames per second.

**Other > Calendar...** switches between the computer's local time and
a virtual clock that advances while the emulator runs. Enter a date from
1980 through 2079, or choose **Set to now** to copy the local time.
Use **Emulate > Save VM config...** to keep the calendar, clock adjustment
and title bar settings for the next session.

The examples in [tests/sample/np2_thread/](tests/sample/np2_thread/) and
[tests/sample/np2_tickcount/](tests/sample/np2_tickcount/) link against
`np2_runtime` and SDL3. Each returns zero on success. The queue example covers
closing a queue, draining it and reusing a full ring.

Run `python tests/check_frame_pacing.py path/to/np2_host.dll` with an existing
host library to check frame intervals and No wait. The test also compares
WAV sample counts with CPU cycles at fixed and alternating multipliers.
It uses a temporary configuration and SDL dummy devices.

## SDL3 desktop input

Use F11 or the middle mouse button to open or close the menu. The arrow keys
and Enter navigate the menu. Escape closes it. Opening the menu or switching
away from the window releases held keys and mouse buttons and centers the
emulated joystick.

Joystick input is off by default. Set `Joystick=true` in the INI file to
enable it. An empty `Joy1_dev` selects device zero and uses its SDL gamepad
mapping if available. To select a device by its raw joystick index, run
`sdlnp21kai --list-joysticks` and set `Joy1_dev` to the listed number.
Indices start at zero and can change when devices are reconnected.

| INI key | Meaning |
| --- | --- |
| `keyboard` | PC keyboard layout, `101` or `106`. |
| `Joy1amap` | Horizontal and vertical axes, in hexadecimal. Default `00 01`. |
| `Joy1bmap` | Four button indices, in hexadecimal. Default `00 01 ff ff`. |
| `Joy1_btn` | PC-98 button assignments. Default `01 02 05 06` maps the last two slots to rapid fire. |
| `ANLG_JOY` | Use analog axes for the emulated game port on supported boards. |

Use `ff` to disable an axis or button slot. If the selected device cannot be
opened or is disconnected, the emulator reports the error and stops reading
that device. Reconnect it and reset the emulator to retry. If the device
number changed, update the INI file and restart.

## Audio output

Both frontends mix game audio, floppy seeks and the board relay into one
stereo playback device. The Win32 configuration dialog lists the available
devices. Choose `Default` to follow the system or select a device and reset.
On the SDL desktop, run `sdlnp21kai --list-audio-devices` and copy the full
name into `snddev_n` in the INI file before starting the emulator.

| INI key | Meaning |
| --- | --- |
| `sounddrv` | SDL desktop playback driver, `SDL` or `nosound`. |
| `snddev_n` | Empty follows the system. A name must match exactly one device. |
| `volume_M` | Game volume from 0 to 100. |
| `Seek_Snd` | Enables floppy seek sounds. |
| `Seek_Vol` | Shared hardware effects level from 0 to 100. |
| `FDDSndVol` | Floppy level from 0 to 200 percent, initially 100. |
| `BrdSndVol` | Relay level from 0 to 200 percent, initially 100. |

If the selected device is missing, ambiguous, disconnected or cannot open,
the frontend reports the error and stops playback. It keeps the saved name.
Reconnect the device and reset, or change the selection. The same error
appears if the system has no default output. The old `snddev_t`, `FDDSndDev`
and `BrdSndDev` settings are ignored. A previous `snddev_n` still works
when it matches a unique SDL3 device name.

## BIOS, fonts and configuration

<details><summary>
BIOS and rhythm files
</summary><div>

- bios.rom
- font.rom or font.bmp
- itf.rom
- sound.rom
- (bios9821.rom or d8000.rom<br>But I never see good dump file.)
- 2608_bd.wav
- 2608_sd.wav
- 2608_top.wav
- 2608_hh.wav
- 2608_tom.wav
- 2608_rim.wav

To get BIOS files, you need actual PC-98 machine.<br>
Start MS-DOS on the actual PC-98 and execute the GETBIOS command<br>
(included in the tools/np2tool/np2tool.zip floppy image)<br>
to create BIOS files.<br>

Rhythm sound files are dumped from PC-98 machine with FM sound gen.<br>
</div></details>

<details><summary>
Fonts
</summary><div>

The recommended font for NP2kai is the original font.rom from a PC-98 computer.<br>

### Windows

You can use 'MS Gothic'. To install it in Windows,<br>
'install files East Asian languages' in the 'language' settings.<br>

After installation, put 'msgothic.ttc' file's shortcut named 'default.ttf' in the BIOS directory.<br>
(Delete 'font.tmp')<br>
And start NP2kai.

### Linux

I recommend use 'Takao Gothic'.<br>
Install with the following command:
After installation, put 'TakaoGothic.ttf' file's shortcut in the BIOS directory with:<br>
```
sudo apt install 'fonts-takao-*'
```
and
```
ln -s /usr/share/fonts/truetype/takao-gothic/TakaoGothic.ttf BIOSdirectory/default.ttf'
```
Delete 'font.tmp', and start NP2kai.<br>

You can use 'Noto Sans Mono CJK' or 'MS Gothic'(Japanese).
</div></details>

<details><summary>
Tuning performance
</summary><div>

- CPU clock
  Change "CPU Clock Multiplyer".
- Memory size
  Change "RAM Size".
  - MS-DOS 5 or older : lower 16.6MB
  - MS-DOS 6 : lower 64.6MB
- Sound device
  - 26K: for old games.
  - 86: for newer games.
- Sound Generator (to change need reset)
  - fmgen: fmgen sound generator.
  - Default: NP2's default sound generator.
- How to set GDC 2.5MHz/5MHz?
1. Press End key(assigned Help key) + reset
2. Select 'ディップスイッチ２'(DIP switch 2)
  </div></details>

<details><summary>
RetroPie with SDL3
</summary><div>

1. Install the Japanese font.
```
sudo apt-get install fonts-droid fonts-horai-umefont
```
2. Install the SDL3 executable from your build directory.
```
sudo mkdir -p /opt/retropie/emulators/np2kai
sudo cp sdlnp21kai /opt/retropie/emulators/np2kai/np2kai
```
3. Put the BIOS files in `~/.config/sdlnp21kai/` or, if set, `$XDG_CONFIG_HOME/sdlnp21kai/`.
4. Link the font in the BIOS directory.
```
ln -s /usr/share/fonts/truetype/horai-umefont/ume-ugo4.ttf "${XDG_CONFIG_HOME:-$HOME/.config}/sdlnp21kai/default.ttf"
```
5. Install the carbon-mod theme for Japanese text.
```
git clone https://github.com/eagle0wl/es-theme-carbon.git
sudo cp -r ./es-theme-carbon /etc/emulationstation/themes/carbon-mod
```
6. Add the PC-98 entry to /etc/emulationstation/es_systems.cfg.
```
sudo nano /etc/emulationstation/es_systems.cfg
```
```
      </system>
      <system>
        <name>pc98</name>
        <fullname>PC-98</fullname>
        <path>/home/pi/RetroPie/roms/pc98</path>
        <extension>.d88 .88d .d98 .98d .fdi .xdf .hdm .dup .2hd .tfd .nfd .hd4 .hd5 .hd9 .fdd .h01 .hdb .ddb .dd6 .dcp .dcu .flp .bin .fim .img .ima .D88 .88D .D98 .98D .FDI .XDF .HDM .DUP .2HD .TFD .NFD .HD4 .HD5 .HD9 .FDD .H01 .HDB .DDB .DD6 .DCP .DCU .FLP .BIN .FIM .IMG .IMA .thd .nhd .hdi .vhd .sln .hdn .hdd .THD .NHD .HDI .VHD .SLN .HDN .HDD .m3u .M3U</extension>
        <command>/opt/retropie/supplementary/runcommand/runcommand.sh 0 _SYS_ pc98 %ROM%</command>
        <platform>pc98</platform>
        <theme>pc98</theme>
        <directlaunch/>
      </system>
      <system>
```
7. Set the SDL executable as the default emulator in /opt/retropie/configs/pc98/emulators.cfg.
```
cd /opt/retropie/configs
sudo mkdir -p pc98
cd pc98
sudo nano emulators.cfg
```
```
np2kai="/opt/retropie/emulators/np2kai/np2kai %ROM%"
default="np2kai"
```
8. Launch ES and set "CARBON-MOD" to "THEME-SET".
</div></details>

## Informaion

<details><summary>
Key repeat (SDL)
</summary><div>

To use Key-repeat, enable it in the menu.<br>
On default, Key-repeat's delay is 500ms, Key-repeat's interval is 50ms.<br>
</div></details>

<details><summary>
Using CD-ROM drive
</summary><div>

To use a CD drive with MS-DOS 6.2,<br>
write follow to CONFIG.SYS.<br>
<code>LASTDRIVE=Z</code><br>
<code>DEVICE=A:&yen;DOS&yen;NECCDD.SYS /D:CD_101</code><br>
And write follow to AUTOEXEC.BAT.<br>
<code>A:&yen;DOS&yen;MSCDEX.EXE /D:CD_101 /L:Q</code><br>
Then, you'll can use CD drive as Q drive.
</div></details>

<details><summary>
How many files(0-15)?
</summary><div>

This screen boots as PC-98 ROM BASIC mode.<br>
You found the BIOS files.<br>
Your floppy/harddisk image isn't mounting correctly.<br>
Check selecting image files and restart.
</div></details>

<details><summary>
About PC-9801 floppy disk image
</summary><div>

NP2 is made according to PC-98 specifications.<br>

Floppy disk types are 720KB(2DD) and 1.23MB(2HD).<br>
The floppy drive differs from the one of the PC/AT on the hardware level.<br>
(There are a few floppies formatted to 1.44MB(2HD) using MS-DOS 6.2.)<br>

A common mistake is to create a floppy disk image with PC/AT.<br>
Some disk imager for PC/AT software is useful, but can't use PC-98 formatted floppy disk.<br>

To read data from PC-98 formatted floppy disk,<br>
You must use Win2000 older and '3-mode' floppy disk drive.<br>

Also, many PC-98 floppy disks are provided with powerful copy guard for DRM.<br>
If you are in the way, you should use WIZARD V3/V5.<br>
It is better to have no obstacle.<br>

And also, you may simply convert the image format.<br>

VFIC (Virtual Floppy Image Converter)<br>
https://www.vector.co.jp/soft/win95/util/se151106.html<br>

Virtual Floppy Drive<br>
https://sites.google.com/site/chitchatvmback/vfd<br>
</div></details>

<details><summary>
Hard disk image
</summary><div>

DiskExplorer is useful for hard disk image management.<br>
This software can access files in image nicely.<br>
Only FAT is supported, NTFS does not correspond.<br>

DiskExplorer<br>
https://hp.vector.co.jp/authors/VA013937/editdisk/index.html<br>
</div></details>

<details><summary>
Text editor
</summary><div>

MS-DOS for PC-9801 include 'SEDIT.EXE' text editor.<br>
Also there is 'VZ Editor' product.
</div></details>

<details><summary>
About LHA(lzh) archived file
</summary><div>

File has extention '.lzh' is compressed file by [LHA](https://www.vector.co.jp/soft/dos/util/se002413.html).<br>
If to extract only, you can use [LHE](https://www.vector.co.jp/soft/dos/util/se017776.html).
</div></details>

<details><summary>
File manager
</summary><div>

To file management, you can use [FILMTN](https://www.vector.co.jp/soft/dos/util/se001385.html) and [LHMTN](https://www.vector.co.jp/soft/dos/util/se001396.html),<br>
or [FD](https://www.vector.co.jp/soft/dos/util/se000010.html).<br>
</div></details>

<details><summary>
Memory driver
</summary><div>

When booting up a PC-98, the amount of memory is displayed on-screen.
```
MEMORY 640KB + 13312KB
```
640KB is conventional memory.<br>
(For example) 13312KB is extnded memory.

Extnded memory is use as XMS(eXtended Memory Specification)<br>
by HIMEM.SYS is written in CONFIG.SYS.<br>
<code>DEVICE=A:&yen;DOS&yen;HIMEM.SYS</code><br>
Drivers and daemons can be loaded on XMB.<br>
(But EMM386.EXE, SMARTDRV.EXE, NECCD*.SYS cannot be loaded on XMB.)<br>
<code>DEVICEHIGH=A:&yen;DOS&yen;MOUSE.SYS</code><br>
<code>DEVICEHIGH=A:&yen;DOS&yen;RAMDISK.SYS /X 1536</code><br>
8086 or V30 can use HMA(448KB XMS).<br>
i286 or later,<br>
MS-DOS 5 or older can use lower 16MB XMS.<br>
MS-DOS 6 can use lower 64MB XMS.

XMB can use as UMB(386KB), EMB by<br>
EMM386.EXE(old EMM386.SYS) is written in CONFIG.SYS.<br>
<code>DEVICE=A:&yen;DOS&yen;EMM386.EXE /P=64 /UMB /DPMI</code><br>
'/P=64' means using EMS 64page (1page=16KB).<br>
'/DPMI' means with DPMI support.

Normaly, MS-DOS is located on conventional memory.<br>
You can use XMB and UMB, DOS can be located on them,
```
DOS=HIGH,UMB
```

If you use upper 64MB XMB,<br>
you can use [VEM486](https://www.vector.co.jp/soft/dos/hardware/se025675.html) (deposit software)<br>
instead of HIMEM.SYS and EMM386.EXE.<br>
<code>DEVICE=A:&yen;VEM486&yen;VEM486.EXE</code>
</div></details>

<details><summary>
Running Turbo C++ 4.0
</summary><div>

To run Turbo C++ 4.0, use HIMEM.SYS only.
</div></details>

<details><summary>
Running NASM
</summary><div>

To run NASM, use DPMI(HIMEM.SYS + EMM386.EXE + DPMI option).<br>
And before run NASM, set swap with the following command:<br>
<code>A:&yen;NASM&yen;CWSDPMI.EXE -S A:&yen;NASM&yen;CWSDPMI.SWP</code>

CWSDPMI.EXE is loaded on memory continuous.<br>
<code>A:&yen;NASM&yen;CWSDPMI.EXE -P -S A:&yen;NASM&yen;CWSDPMI.SWP</code><br>
To free<br>
<code>A:&yen;NASM&yen;CWSDPMI.EXE -U</code><br>
</div></details>

<details><summary>
Using linker
</summary><div>

I think better linker is genarate 16bit executable one.<br>
(Ex.LNK563)<br>
if Not careful, you can use MASM's linker.<br>
</div></details>

<details><summary>
About MS-C
</summary><div>

When MS-C ver.5 is released, users use MS-DOS 3.0.<br>
MS-C ver.6 is worked on Windows DOS prompt only.<br>
Then MS-C is unconvenience to MS-DOS.<br>
I think Turbo C++ 4.0 is used.
</div></details>

<details><summary>
Network Card
</summary><div>

NP2kai can use NIC that is follow spec.<br>

MELCO LGY-98<br>
IRQ:6<br>
I/O:0x00D0
</div></details>

<details><summary>
WAB (Window Accelerator Boards)
</summary><div>

NP2kai can use WAB (Window Accelerator Boards).<br>

To use WAB, enable WAB in menu and restart.<br>

WAB Type normally uses 'PC-9821Xe10,Xa7e,Xb10 built-in'.<br>

**640x480 256 color support for Windows 3.1**

1. Switch to directory 'A:￥WINDOWS', then run 'SETUP' command.
2. Select display mode '640x480 256色 16ﾄﾞｯﾄ(9821ｼﾘｰｽﾞ対応)', or '640x480 256色 12ﾄﾞｯﾄ(9821ｼﾘｰｽﾞ対応)' for smaller system font, then complete the changes. You may need Windows 3.1 installation disks when applying changes for the display driver.
3. Extract 'EGCN4.DRV' and 'PEGCV8.DRV' from 'MINI3.CAB' in Windows 98 CD.
4. Copy extracted 'EGCN4.DRV' and 'PEGCV8.DRV' to 'A:￥WINDOWS￥SYSTEM' directory, so as to replace the original driver files from Windows 3.1 installation disk.
5. Type 'win' command to check if the driver works well.

**NOTE:** Do not run MS-DOS prompt with fullscreen mode, or your screen will get garbled when switching back to Windows environment.

You can use WAB Type 'WAB-S', 'WSN', 'GA-98NB'.<br>

- WAB-S driver
http://buffalo.jp/download/driver/multi/wab.html<br>

- WSN driver
http://buffalo.jp/download/driver/multi/wgna_95.html<br>

- GA-98NB driver
https://www.iodata.jp/lib/product/g/175_win95.htm<br>
</div></details>

<details><summary>
Hook fontrom (textize)
</summary><div>
Enable 'Hook fontrom' in menu,<br>
Hook to using fontrom and output text to 'hook_fontrom.txt' in BIOS directory.<br>
This function is disable at start NP2kai.<br>
</div></details>

<details><summary>
Debug snapshot
</summary><div>
Debug snapshot is 'save state' plus various information for debug.<br>
(version, SHA-1 hash of FDs and CDs, displaied image, state of machine.)
Those information files are saved into 'debugss' directory in BIOS directory.<br>
<br>
Take snapshot before and after the problem with reproducibility,<br>
This function is used for communication purposes.<br>
(Probably will be large file, so compression with ZIP<br>
and be careful hosting when reporting.)
</div></details>

<details><summary>
Video filter
</summary><div>
Choose **Configure... > Screen > Filters** in the desktop. Profiles and stages
are numbered 1–3 in the dialog and 0–2 in the file. Each
`vf1_p<profile>_p<stage>` row contains eight comma-separated integers.
For example, `vf1_p0_p0 = 1,3,8,0,0,255,0,0` enables grayscale for the
first stage of profile 1.

|Param No|Name|value|
|:---:|:---:|:---:|
|0|Enable|0:OFF/1:ON|
|1|Filter Type No|(follow table Filter Type no)|
|2|Param 0||
|3|Param 1||
|4|Param 2||
|5|Param 3||
|6|Param 4||
|7|Param 5||

|Filter Type No|Filter Name|Param 0|Param 1|Param 2|Param 3|Param 4|Param 5|
|:---:|:---:|:---:|:---:|:---:|:---:|:---:|:---:|
|0|THRU|-|-|-|-|-|-|
|1|NP(Nega/Posi) invert|-|-|-|-|-|-|
|2|Reduce color depth|0–7 bits removed|-|-|-|-|-|
|3|Grayscale|0–8 bits (0 uses 8)|White hue 0–360|White saturation 0–255|White value 0–255|-|-|
|4|V Gamma|1-255:Gamma*10<br>(default 10)|-|-|-|-|-|
|5|Rotate hue|0–360 degrees|-|-|-|-|-|
|6|HSV smoothing|Radius ×10: 5–25|Samples: 1–5|H limit: 0–180|S limit: 0–128|V limit: 0–128|Weight: 0–2|
|7|RGB smoothing|Radius ×10: 5–25|Samples: 1–5|R limit: 0–128|G limit: 0–128|B limit: 0–128|Weight: 0–2|

Smoothing weights: 0 = uniform, 1 = linear, 2 = cosine.
</div></details>

## Release
- Jan 27, 2026
  - merge NP21/W rev.93-98
- Nov 3, 2024
  - merge NP21/W rev.92
- Oct 30, 2023
  - merge NP21/W rev.91
- Oct 24, 2023
  - merge NP21/W rev.90
- Feb 10, 2023
  - merge NP21/W rev.87,88
- Jly 31, 2022
  - merge NP21/W rev.85,86
    - (Exclusion is_nan, is_inf)
- Jan 23, 2021
  - merge NP21/W rev.84
  - [lr]remove m3u file support
- Jan 19, 2021
  - merge NP21/W rev.79
- Oct 22, 2020
  (Thanks to @miyamoto999)
  - Key-repeat
- Sep 28, 2020
  - merge NP21/W rev.78
- Sep 9, 2020
  - [SDL,lr] Fix GRPH and LWin keycode (thanks miyamoto999!)
- Sep 4, 2020
  - Apply to Nixpkgs package
- Aug 19, 2020
  - merge NP21/W rev.77
- Aug 12, 2020
  - fix mouse input off
- Jul 18, 2020
  - merge NP21/W rev.76
- Jul 14, 2020
  - add mouse input off
- Jun 23, 2020
  - merge NP21/W rev.75
- Jun 21, 2020
  - merge NP21/W rev.74
- Jun 15, 2020
  - [not lr] state save/load at first of main loop
- Jun 12, 2020
  - Video filter
- May 22, 2020
  - CMake
  - Emscripten
  - Debug snapshot
- May 10, 2020 (rev.22)
  - merge NP21/W rev.73
- Apr 20, 2020
- May 10, 2020 (rev.22)<br>
  - merge NP21/W rev.73
  - mod OpenDingux
- Apr 19, 2020
  - J2K/J2M -> JoypadMode
    - add ATARI joypad
- Apr 9, 2020
  - hook fontrom (textize)
- Apr 5, 2020
  - [Windows]
    - add send to SSTP(伺か,ukagaka) from xnp2
    - apply wide character (inner UTF-8)
  - add codecnv
    - UTF-32(UCS4)
- Apr 2, 2020
  - reform compiler options
- Mar 31, 2020
  - [libretro] fix input
    - mash trigger, too fast move
    - J2K 'Manual' setting lost
    - add S2M click shift (l to r) button (default R1)
- Mar 30, 2020
  - add LittleOrchestraL, MultimediaOrchestra from np2s
- Mar 28, 2020
  - Merge NP21/W rev.72
  - [libretro] using lr file stream API
  - safe string function
  - np2min/np2max to MIN/MAX
  - common base compiler.h (compiler_base.h)
  - [X11] fix SUPPORT_PC9821
  - [SDL2] mod Windows file access
- Mar 13, 2020
  - Merge NP21/W rev.71
    - [libretro] add CPU feature
    - fix Sound Blaster 16 (OPL3)
    - GamePort on soundboards
- Mar 6, 2020
  - [SDL2/X11] fix default.ttf
- Mar 2, 2020
  - Using absolute/rerative path in .m3u and .cmd list file
  - [libretro] not remember last HDD mount
- Feb 18, 2020
  - fix V30 and 286 flag register
- Feb 4, 2020
  - Merge NP21/W rev.70 strongly
  - Merge NP21/W rev.70
  - update libretro-common
- Jan 29, 2020
  - fix X11 no sound (please check 'sounddrv = SDL' in .config/xnp2kai/xnp2kairc)
  - fix for GKD350H
  - fix for GCW0
- Jan 26, 2020
  - mod mouse cursor moving.
- Jan 15, 2020
  - Support again SDL1
  - fix bool
- Dec 10, 2019 (rev.21)
  - Merge NP21/W 0.86 rev.69
    - HAXM
- Nov 19, 2019
  - fix Android makefile
  - merge yoshisuga/tvos THANKS!!
    - add libretro/tvOS port
  - merge part of swingflip/master THANKS!!
    - add xx Clasic port
  - merge part of yksoft1/emscripten THANKS VERY MUCH!!
  - [SDL2 & libretro]
    - fix WAB type value
    - mod to apply UTF-8
    - fix SUPPORT_LARGE_HDD
    - WinNT4/200 IDE Fix
  - fix Makefile21
- Jul 14, 2019 (rev.20)
  - Merge NP21/W 0.86 rev.62-63
- Jun 23, 2019
  - modify default cfg/BIOS location (np2kai or 'np21kai')
- Jun 21, 2019
  - Fix SDL2 build and install
  - Merge NP21/W 0.86 rev.57-61
  ...<br>
- Jan 24, 2019
  - Merge NP21/W 0.86 rev.56
- Jan 13, 2019
  - Merge NP21/W 0.86 rev.55
- Jan 9, 2019
  - Merge NP21/W 0.86 rev.53,54
- Dec 22, 2018
  - Merge NP21/W 0.86 rev.52
- Dec 19, 2018
  - Merge NP21/W 0.86 rev.51
- Dec 16, 2018
  - Fix WAB
- Dec 14, 2018
  - Merge NP21/W 0.86 rev.50
- Dec 10, 2018 (rev.18)
  - Merge NP21/W 0.86 rev.48,49
- Nov 29, 2018
  - Add MIDI support
- Nov 25, 2018
  - Merge NP21/W 0.86 rev.47
- Oct 28, 2018
  - Merge NP21/W 0.86 rev.46
- Oct 14, 2018
  - Merge NP21/W 0.86 rev.45
- Sep 27, 2018
  - Merge NP21/W 0.86 rev.44
- Aug 22, 2018
  - Apply for libnvl.so
  - Merge NP21/W 0.86 rev.43
- Jun 27, 2018 (rev.17)
  - Merge NP21/W 0.86 rev.42
- Jun 19, 2018
  - Add Joy2Key manual mode
  - Merge NP21/W 0.86 rev.41
  - Read GP-IB BIOS.(not work)
- Apr 26, 2018
  - Add build for GCW Zero
- Apr 2, 2018 (rev.16)
  - Add WAB (and a little tune)
- Mar 18, 2018
  - Merge NP21/W 0.86 rev.40
- Mar 9, 2018
  - [X11] add UI
  - [SDL2] add and fix UI
- Mar 4, 2018
  - refine keyboard map
- Feb 28, 2018
  - [SDL2] config file selectable by command line
- Feb 20, 2018
  - FONT.ROM/FONT.BMP can be loaded lower case.
- Feb 19, 2018
  - [libretro] Apply disk swap interface
- Feb 17, 2018
  - [X11] Mouse moving is more smopothly (Thanks frank-deng)
  - Using *.img *.ima type floppy image (Thanks frank-deng)
- Feb 14, 2018
  - Fix parse CUE sheet (Thanks frank-deng)
- Feb 6, 2018 (rev.15)
  - NP2 namespace change to NP2kai
  - [SDL2] Locate of config files is ~/.config/np2kai
  - [X11] Locate of config files is ~/.config/xnp2kai
- Feb 5, 2018
  - Merge NP21/W 0.86 rev.38
- Feb 4, 2018
  - Add setting Joy to Mouse cursor speed up rasio
- Dec 5, 2017
  - Default GDC clock is 2.5MHz
  - In Joy2Mousem, mouse speed up with R button
- Nov 18, 2017
  - Merge NP21/W 0.86 rev.37
- Oct 26, 2017
  - Apply to 1.44MB FDD floppy image file
- Oct 21, 2017 (rev.14)
  - Merge NP21/W 0.86 rev.36
    - Mate-X PCM
    - Sound Blaster 16
    - OPL3 (MAME codes is GPL licence)
    - Auto IDE BIOS
- Oct 16, 2017 (rev.13)
  - Refix BEEP PCM
- Oct 2, 2017 (rev.13)
  - remove CDDA mod
- Sep 20, 2017
  - [SDL2] Use SDL2 mixer
- Sep 16, 2017
  - Add RaSCSI hdd image file support
- Sep 14, 2017 (rev.12)
  - [libretro] (newest core binary is auto released by buildbot)
  - Fix triple fault case
- Sep 7, 2017
  - Fix BEEP PCM
- Aug 27, 2017 (rev.11)
  - Merge NP21/w rev.35 beta2
  - [libretro] state save/load
- Aug 23, 2017 (rev.10)
  - Merge NP21/w rev.35 beta1
- Aug 22, 2017
  - Merge 私家
    Merged
    - AMD-98 Joyport
    - S98V3
    - Otomichanx2
    - V30 patch
    - VAEG fix
    - CSM voice
    *Couldn't merged*
    - LittleOrchestra
    - MultimediaOrchestra
    - WaveRec
  - Merge kaiE
    - force ROM to RAM
    - CDDA fix
    - Floppie fix
- Aug 21, 2017
  - Apply libretro-super build
- Aug 17, 2017 (rev.9)
  - Apply fmgen
- Aug 3, 2017 (rev.8)
  - Apply HRTIMER
  - [libretro] input underscore(_) for western keyboard
  - [libretro] Add Joy2Key (thanks Tetsuya79)
- Jul 24, 2017 (rev.7)
  - Apply network
- Jul 18, 2017 (rev.6)
- Jul 17, 2017
  - Apply HOSTDRV
  - [libretro] Add Joy2Mouse mode (switch at config menu)
- Jul 4, 2017
  - rename to 'kai'
- Jun 28, 2017
  - [libretro] Applicate to libretro port
- Jun 21, 2017
  - [X11] Applicate to X11 port
- Jun 20, 2017 (rev.6 beta)
  - [NP21] fix for VGA
- Jun 19, 2017
  - [NP21] fix IA-32
  - more memory size available
- Jun 18, 2017
  - more avilable FDD/HDD/CD-ROM image
  - [NP21] FPU (fpemul_dosbox.c is GPL licence, others is MIT licence)
- Jun 12, 2017
  - COM
  - MIDI
  - JOYSTICK
  - IDE (can't use CD-ROM yet)
  - SDL_Keycode -&gt; SDL_Scancode
  - Save BMP
  - State Save
- Jun 4, 2017
  - [NP21] お察しください
- Jun 1, 2017
  - First release

## ToDo

### SDL3
  - lvgl ?

### Windows
  - local UTF-8 to Wide conversion
  - build for Win9x
  - VST SDK 3
  - BMS dialog

## Reference

- Neko Project 2 (ねこープロジェクトII)
http://www.yui.ne.jp/np2
- NP2 for Raspberry Pi
https://github.com/irori/np2pi/wiki/NP2-for-Raspberry-Pi
- NP2 addon to RetroPie
http://eagle0wl.hatenadiary.jp/entry/2016/10/07/213830
- NP21/W
https://sites.google.com/site/np21win/home
- Neko Project 2 (PC98 emulator) port for libretro/RetroArch
https://github.com/meepingsnesroms/libretro-meowPC98

