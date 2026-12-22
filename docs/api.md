# API

`include/spo.h` has the full API. Call everything from the GL thread, except
`spo_sample`.

## Lifecycle

1. With the GL context current, call `spo_init`. The library gets GL functions
   only through `get_proc_address`. A null `config_path` keeps settings in
   memory.
2. Register pages, options, counters and indicators. This closes at the first
   `spo_frame`.
3. Pass every input event to the overlay before the game.
4. Draw the game, call `spo_frame(width, height)`, then swap. Keep doing this
   while the menu is open.
5. Call `spo_config_save()` when `spo_config_dirty()` is set, then
   `spo_shutdown()` while the context is still current. If the context was
   lost, call `spo_context_lost()` before shutdown.

## Settings

Up to 8 pages of 8 options each: toggles, choice lists (up to 16 entries),
integer sliders and action buttons. Each page is a tab in the menu. Keys use `a-z`, `0-9`, `_` and `-`, at
most 32 characters. Labels are at most 24 bytes.

A saved value replaces the default when the option is registered. Your
`on_change` callback runs at registration and on every change. Return an
error to reject the value.

`spo_notice(text)` shows up to 80 bytes under the menu's help text for 4 s,
for example the result of an action. A settings error shown there takes
precedence. It may be called from an `on_action` callback.

In C++, `spo::page` from `spo.hpp` stores each option straight into an atomic,
whose value at registration is the default:

```cpp
std::atomic<bool> invert_y{false};
std::atomic<int> layout{0};
static const char *const layouts[] = {"GameCube", "HD"};

spo::page game("game", "Game");
game.toggle("invert_y", "Invert camera Y", "Right stick up looks up", invert_y)
    .choice("layout", "Button layout", "HD: L2 aims, R2 fires", layouts, layout);
if (game.result() != SPO_OK) { /* the first error */ }
```

Ports keep the player's game settings in a tab called Game.

## Counters and indicators

Up to 8 of each.
- Counters show a number with 0 to 3 decimals. NaN hides the counter.
- Indicators show on or off.

## Input

- Guide pressed and released alone within 0.5 s opens the menu. Pressing another
  button or moving a stick while Guide is held passes it through to the
  firmware, and so does a longer hold, which covers Menu+volume hotkeys the
  overlay cannot see. A stick that rests off centre does not block the menu.
- In the menu: up and down move, left and right change a value, South toggles
  or runs the row, East and Guide close the menu. L1 and R1 switch tabs and
  wrap around.
- The menu saves when it closes if a setting changed and `config_path` is set.
  A save error shows in the menu.
- While the menu is open, `spo_input_captured()` is true and the overlay
  consumes every event. Buttons still held when it closes stay captured until
  released.
- `on_pause` runs when the menu opens and closes. Clear held game input
  there; pausing the game is up to you.

Without SDL, use `spo_handle_input`, `spo_handle_axis` and `spo_input_sync`.

## Face buttons

SDL's controller buttons are positional: `a` is the bottom (south) button and
`b` the right (east) one. Some firmware ships label-based mappings instead, with
`a` bound to the button printed A, which is the east button on Nintendo-style
handhelds. Ports that expect positions then get A and B, and X and Y, swapped.

Before `main` runs, the library rewrites `SDL_GAMECONTROLLERCONFIG` in its own
process so these mappings become positional: it exchanges the `a` and `b`
bindings and the `x` and `y` bindings of each line it recognises as
label-based, and leaves every other line and field as it was. A line is
label-based when:

- its GUID is a pad in `src/pad.c` whose physical layout is verified and its
  `a`, `b`, `x` and `y` bindings are that pad's label-based ones. Today this is
  the R36S' GO-Super Gamepad and the RG DS' retrogame_joypad
  (`a:b1,b:b0,x:b2,y:b3`), or
- muOS' `retro.txt` and `modern.txt` in
  `/opt/muos/share/info/gamecontrollerdb/` both have the pad, the line's
  bindings are `retro.txt`'s, and `retro.txt` is `modern.txt` with both pairs
  exchanged, or
- its `a`, `b`, `x` and `y` bindings are the buttons EmulationStation's
  `es_input.cfg` calls `a`, `b`, `x` and `y` for that pad (EmulationStation's
  `a` is the east button). This is checked only
  - on KNULLI while the port runs with "SWITCH A/B and X/Y" on
    (`/var/run/ports_xbox_layout.flag` exists), and
  - on ROCKNIX, whose default PortMaster layout, Nintendo, binds this way.

  The check assumes the pad was set up in EmulationStation as it asks, with `a`
  on the east button.

The same pads get the right stick (`rightx:a2,righty:a3`) when their line binds
the left one and leaves out the right one, as BananaOS does on the RG DS. A
right stick added later with `SDL_GameControllerAddMapping` has no effect: SDL
ranks the environment variable higher.

Each pad changed is named once on stderr. Mappings loaded from
`SDL_GAMECONTROLLERCONFIG_FILE` or added with `SDL_GameControllerAddMapping`
are not changed; SDL lets the environment variable override the file.

The last row of the Overlay tab, "Face buttons", is a per-port choice on top of
that. **As set** (the default) changes nothing. **Swapped** exchanges A with B
and X with Y, for firmware the rewrite does not recognise or a player who wants
the other layout. It takes effect at once, is saved as `face_buttons` in the
`[spo]` section of the port's config file, and applies to the port's own
process only. No system setting is read or written.

The menu reads SDL's buttons without the option: South toggles a row and East
closes the menu.

- **Preload shim:** nothing to do. The shim swaps `SDL_CONTROLLERBUTTONDOWN` and
  `SDL_CONTROLLERBUTTONUP` events returned by `SDL_PollEvent`, `SDL_WaitEvent`
  and `SDL_WaitEventTimeout`, in place and without queueing, and the result of
  `SDL_GameControllerGetButton`.
- **SDL2 port that links the library:** `spo_handle_sdl_event` takes a const
  event. After it returns 0, call `spo_map_sdl_event(&event)` before the game
  reads the event, and pass the button to `spo_face_button` before
  `SDL_GameControllerGetButton`.
- **SDL3 host:** `spo_map_sdl3_event(&event)` does the same for
  `SDL_EVENT_GAMEPAD_BUTTON_DOWN` and `UP`. A host that maps its own controller
  events, as Starlet does, calls `spo_face_button(sdl_button)` on the button
  number before its own mapping, or checks `spo_face_buttons_swapped()`.
  `spo_face_button` also covers `SDL_GetGamepadButton`.

`spo_face_button(n)` exchanges 0 and 1 and exchanges 2 and 3 while the option is
Swapped, and returns every other number, or any number with the option off,
unchanged. It reads one word and may be called from any thread.

Raw joystick reads (`SDL_JoystickGetButton`, `SDL_JOYBUTTONDOWN` and
`SDL_JOYBUTTONUP` events) are not changed.

## Sampling

On Linux, a nice-19 thread reads `/proc` and `/sys` once a second. The render
thread uses the latest values without waiting. With
`SPO_INIT_NO_SAMPLER_THREAD` there is no thread: call `spo_sample()` from your
own, and stop before `spo_shutdown()`.

GPU load comes from the devfreq `load` file. Without one, it comes from the Mali
GPU_ACTIVE hardware counter (kbase job manager driver 11.x, `/dev/mali0`), read once a
second while the item is shown; if the counter reader cannot start, the value shows "Not available".

## Overlay items

Each value is its own toggle and sits in a fixed column, so rows line up. A row
shows when one of its values is on. Rows follow MangoHud's order; the graph sits
under the FPS row.

| Row | Values |
| --- | --- |
| GPU | `gpu_load`, `gpu_clock` |
| CPU | `system_cpu` (load of all cores), `cpu_clock`, `temperature` |
| RAM | `ram` (system RAM in use, MB) |
| PROC | `rss` (the game's resident memory, MB) |
| BAT | `battery`, `charging`, `power` (watts drawn from the battery) |
| one per port counter and indicator | its key |
| FPS | `fps`, `frame_time`, `low_1` |
| graph | `graph` |
| OVERLAY | `self_cost` (wall time of `spo_frame` plus the sampler thread's CPU time, per frame) |

`power` needs the battery's current, which AmberELEC, ROCKNIX and spruceOS report
on the devices tested and the H700 kernels do not. It reads `--` while charging.

GPU load needs a kernel file for it, which the H700 kernels (muOS, KNULLI) do
not have. There the Show tab lists it as not available and skips it. The old
`process_cpu` and `mem_available` keys are ignored.

Presets: Off, FPS, Basic (FPS and frame time), Graph (adds the graph, CPU load
and GPU load) and Full (everything available). `spo_overlay_get` reports the
preset that matches the toggles, or `custom` when none does; `spo_overlay_set`
takes `items` and derives both.

## Second screen

On a handheld with two display panels the overlay and its menu go to the second
screen instead of over the game. This needs `src/sdl2.c`, which a port already
compiles for `spo_handle_sdl_event`, and an SDL window with a GL context on the
thread that calls `spo_init`. A port needs no change for the overlay; a new pin
and rebuild is enough.

- SDL3 hosts: `src/sdl3.c` has the screen and nothing else. CMake compiles it into
  `spo::static` when `SPO_BUILD_SDL3` is on, which is the default when `SDL3::SDL3` is
  already a target. Pass every event to `spo_handle_sdl3_screen_event` and keep mapping
  controller events to `spo_handle_input`, `spo_handle_axis` and `spo_input_sync`. Under the
  SDL3 shim (video driver `sdl2`), detection reads `SDL3SHIM_SDL2_VIDEODRIVER`.
- Detection: two connected internal panels in `/sys/class/drm` (DSI, eDP, LVDS
  or DPI connectors, so an HDMI display does not count), or
  `DEVICE_HAS_DUAL_SCREEN` set to `Y`, `true` or `1`, under the Wayland or X11 SDL
  driver. `SPO_SECOND_SCREEN=off` turns it off, `force` skips detection and the
  check below. Output names and which panel is on top are never assumed.
- The window is created when something is first shown, titled `Secondary`
  (`SPO_SCREEN_TITLE` changes it) so that a compositor rule can send it to the
  other output. If SDL does not report it on a different display than the game
  window within three seconds, it is closed and the overlay stays over the game.
- The window has its own GL context, shared with the game's, and its own thread.
  The game thread lays the overlay out for the screen's size and copies the mesh
  at most every 33 ms; the thread draws at 10 Hz, or 30 Hz with the menu open,
  and swaps without waiting for vsync. The game never draws, swaps or waits
  for it.
- Output power: before opening, the outputs sway reports as powered off are read over its IPC socket
  (`SWAYSOCK`, else `sway-ipc.*.sock` in `XDG_RUNTIME_DIR`). When the window closes, a small detached
  process puts exactly those back with `output NAME power off`. It acts when the screen is closed or
  the game exits, and also when the game is killed or crashes, because it waits on a pipe that only the
  game holds. Nothing is changed without sway or when the output was already on.
- With nothing to show for 1.5 s (overlay alone, not a port's screen) the window is closed; it opens
  again, in about 5 to 30 ms, when something is shown.
- The menu keeps its pad input. If the second screen is touched, a tap acts on
  the tab or row under it, a drag over the rows scrolls and a tap outside the
  panel closes the menu. The Overlay tab has a Screen row (Second or Game); it
  is saved as `screen=0` (Second) or `screen=1` (Game) in `[spo]` and only shows
  on a device with a second screen.

A port can draw its own content there:

```c
spo_screen_desc d = {sizeof d, 0, draw, touch, user, 30};
if (spo_screen_open(&d) == SPO_OK) { /* draw runs on the screen's thread */ }
```

`draw(info, user)` runs with the screen's context current; the target is cleared
first and the overlay is drawn after it. Textures and buffers of the game's
context are visible; call `glFlush` on the game side before the screen reads
what it wrote, and call `spo_screen_invalidate()` when there is something new
(`max_hz` caps the rate). `touch(finger, phase, x, y, user)` gets `SPO_TOUCH_DOWN`,
`MOVE` and `UP` with x and y from 0 to 1, from the thread that calls
`spo_handle_sdl_event`, except while the menu is open. `spo_screen_info_get`
reports the size and whether touch has arrived on this screen
(`SPO_SCREEN_TOUCH`). `SPO_SCREEN_NO_OVERLAY` keeps the overlay on the game
screen. `SPO_UNSUPPORTED` from `spo_screen_open` or `spo_screen_info_get` means a
single-screen device: draw on the game screen as before.

## Config file

```ini
[spo]
format=1
preset=3
custom=0
anchor=top_left
font_scale=2
background_opacity=65
text_opacity=100
graph_samples=120
fps_low=30
fps_high=60
screen=0
face_buttons=0

[spo.items]
fps=1
frame_time=1
graph=1
charging=0

[spo.counters]
objects=1

[port.graphics]
vsync=1
```

`[spo.items]` applies when `custom=1`. A `charging` key that is missing follows
`battery`. Counters and indicators have their own `[spo.counters]` and
`[spo.indicators]` sections, keyed by the key you registered.

Saves are atomic: a temp file is written, then renamed over the old one. Your
port creates the directory.

`font_scale` picks the font: 1 is 6x12, 2 is 8x16 (the default), 3 is 12x24 and
4 is 16x32. If the overlay does not fit the screen it uses the next smaller one.

## Preload shim

`libspo_preload.so` (`-DSPO_BUILD_PRELOAD=ON`) adds the overlay to an SDL2
application that renders with OpenGL, GLES or `SDL_Renderer` and does not link
the library:

```sh
SPO_CONFIG=conf/overlay.ini SPO_PORT_NAME="My Port" \
LD_PRELOAD=./libspo_preload.so ./my_port
```

`tools/build_preload.sh OUTPUT_DIR` builds it for AArch64 in Docker.

It hooks `SDL_GL_SwapWindow`, `SDL_RenderPresent`, `SDL_PollEvent`,
`SDL_WaitEvent` and `SDL_WaitEventTimeout`. The first swap with a context current
initialises the overlay on that window; every later swap on that window and
thread draws it into the default framebuffer before the real swap. Events the
overlay consumes never reach the application. An `SDL_Renderer` that does not
draw with OpenGL or GLES gets no overlay, and the shim says so on stderr. While
the menu is open, `SDL_GameControllerGetButton`, `SDL_GameControllerGetAxis` and
`SDL_GetKeyboardState` report nothing, for applications that read state instead
of events. An application that reads events
with `SDL_PeepEvents` is not covered, including by [Face buttons](#face-buttons).

| Variable | Use |
| --- | --- |
| `SPO_CONFIG` | Config file path. Unset keeps settings in memory. |
| `SPO_SETTINGS` | Settings file, below. |
| `SPO_PORT_NAME`, `SPO_PORT_VERSION` | Shown on the About tab. |
| `SPO_PORT_AUTHOR` | Shows "Port by <author>" for 5 seconds at start and on the About tab. |

## Settings file

A launcher-only port declares its own tabs and options in an ini file named by
`SPO_SETTINGS`. Each `[page key]` is a tab and each `[option page.key]` is a row,
registered through `spo_register_page` and `spo_register_option`, so the limits
above apply.

```ini
[page graphics]
label = Graphics

[option graphics.vsync]
type = toggle
label = Vsync
default = 1

[option graphics.msaa]
type = choice
label = Anti-aliasing
help = Samples per pixel.
choices = Off, 2x, 4x
default = 0

[option graphics.scale]
type = integer
label = Render scale
min = 25
max = 100
step = 25
default = 100
```

`type` is `toggle`, `choice` or `integer`. Values are saved in the config file
under `[port.<page>]`; a choice is saved as its index. A change in the menu shows
"Applies at the next start". Lines that cannot be used are reported on stderr
and skipped.

A launcher reads a saved value with one line; an empty result means the default:

```sh
msaa=$(awk -F= '/^\[/{s=$0} s=="[port.graphics]" && $1=="msaa"{print $2}' conf/overlay.ini)
```

## Colours

The colours are MangoHud's.

- FPS is red below `fps_low`, yellow below `fps_high` and green from there.
  Rates within 2% of a threshold count as reaching it, so 59.94 is green. The
  defaults are 30 and 60. `spo_target_fps_set(t)` sets them to t/2 and t; 0
  restores the values from the ini.
- A colour change shows only after the new colour has held for a second. The
  colour starts white for the first second.
- Frame time and 1% low are not coloured.
- The graph is one colour. Its scale is twice the frame time at `fps_high`,
  and a line marks that frame time.
- CPU and GPU load turn yellow from 60% and red from 90%. Temperature, RAM
  and battery are not coloured.

## GL state

Everything is created in `spo_init`: three buffers used in turn, one shader and a
256×256 atlas. A changed mesh goes into the buffer drawn three frames earlier; the
frame graph comes from a uniform array. The atlas holds one font size and the
controller glyphs of the menu, drawn at that size into the cells the font leaves
free. It is uploaded again when the size changes. Each frame saves the state below, draws once and restores it:
- program, texture unit 0 and its sampler;
- buffers, VAO and vertex attributes; on ES3, uniform buffer binding 0;
- blend state, enables, viewport and color mask;
- unpack row length, skips and buffer.

The overlay draws into the bound framebuffer. End transform feedback,
conditional rendering and timer queries before `spo_frame`.
