# API

`include/spo.h` has the full API. Call everything from the GL thread, except
`spo_sample`.

## Lifecycle

1. With the GL context current, call `spo_init`. The library gets GL functions
   only through `get_proc_address`. A null `config_path` keeps settings in
   memory.
2. Register pages, options, counters and indicators, before the first
   `spo_frame`.
3. Pass every input event to the overlay before the game.
4. Draw the game, call `spo_frame(width, height)`, then swap. Keep doing this
   while the menu is open.
5. On exit, call `spo_config_save()` when `spo_config_dirty()` is set, then
   `spo_shutdown()` while the context is still current. If the context was
   lost, call `spo_context_lost()` first.

## Settings

A port can have 8 pages of 8 options. Each page is a tab in the menu. An option
is a toggle, a choice list (up to 16 entries), an integer slider or an action
button. Keys use `a-z`, `0-9`, `_` and `-`, at most 32 characters. Labels are at
most 24 bytes.

A saved value replaces the default when the option is registered. Your
`on_change` callback runs at registration and on every change. Return an
error to reject the value.

`spo_notice(text)` shows up to 80 bytes under the menu's help text for 4 s,
for example the result of an action. A settings error takes its place. An
`on_action` callback may call it.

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

Name the tab with the player's game settings Game, as the other ports do.

## Counters and indicators

A port can have 8 of each.

- Counters show a number with 0 to 3 decimals. NaN hides the counter.
- Indicators show on or off.

## Input

- Guide pressed and released alone within 0.5 s opens the menu. A longer hold,
  another button or a stick movement while Guide is held leaves the menu closed,
  so firmware hotkeys such as Menu+volume keep working. A stick that rests off
  centre doesn't block the menu.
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
`b` the right (east) one. Some firmware ships label-based mappings, with `a`
bound to the button printed A, which is the east button on Nintendo-style
handhelds. In ports that expect positions, A and B, and X and Y, are then
swapped.

Before `main` runs, the library makes these mappings positional. In each
label-based line of `SDL_GAMECONTROLLERCONFIG` it exchanges the `a` and `b`
bindings and the `x` and `y` bindings, for its own process only. Other lines and
fields stay as they were. A line is label-based in one of these cases:

- **Known pad:** its GUID is in `src/pad.c` and its `a`, `b`, `x` and `y`
  bindings are that pad's label-based ones. The pads are the R36S' GO-Super
  Gamepad and the RG DS' retrogame_joypad (`a:b1,b:b0,x:b2,y:b3`).
- **muOS:** `retro.txt` and `modern.txt` in
  `/opt/muos/share/info/gamecontrollerdb/` both have the pad, the line has
  `retro.txt`'s bindings, and `retro.txt` is `modern.txt` with both pairs
  exchanged.
- **KNULLI and ROCKNIX:** its bindings are the buttons that EmulationStation's
  `es_input.cfg` calls `a`, `b`, `x` and `y` for that pad. EmulationStation's `a`
  is the east button, so this assumes the pad was set up as EmulationStation
  asks. KNULLI is checked only while "SWITCH A/B and X/Y" is on for the port
  (`/var/run/ports_xbox_layout.flag` exists). ROCKNIX is always checked, because
  its default PortMaster layout, Nintendo, binds this way.

BananaOS leaves the right stick out of the RG DS' line. When a known pad's line
binds the left stick and not the right one, the library adds
`rightx:a2,righty:a3`. Adding it later with `SDL_GameControllerAddMapping` has no
effect, because SDL ranks the environment variable higher.

AmberELEC binds `guide` to R3 (b15) on the R36S and leaves FN (b16) unbound. The
library binds `guide` to FN and adds `rightstick:b15`, unless the line already
binds R3 or FN to something else.

Each changed pad is named once on stderr. Mappings from
`SDL_GAMECONTROLLERCONFIG_FILE` or `SDL_GameControllerAddMapping` are not
changed.

"Face buttons", the last row of the Overlay tab, applies on top of that:

- **As set** (default) changes nothing.
- **Swapped** exchanges A with B and X with Y, for firmware the library doesn't
  recognise or a player who wants the other layout.

It takes effect at once, applies to the port's own process and is saved as
`face_buttons` in the `[spo]` section of the port's config file. The overlay's
menu ignores it: South toggles a row and East closes the menu.

What a port has to do:

- **Preload shim:** nothing. The shim swaps the `SDL_CONTROLLERBUTTONDOWN` and
  `SDL_CONTROLLERBUTTONUP` events returned by `SDL_PollEvent`, `SDL_WaitEvent`
  and `SDL_WaitEventTimeout`, and the result of `SDL_GameControllerGetButton`.
- **SDL2 port that links the library:** when `spo_handle_sdl_event` returns 0,
  call `spo_map_sdl_event(&event)` before the game reads the event. Pass buttons
  through `spo_face_button` before `SDL_GameControllerGetButton`.
- **SDL3 host:** `spo_map_sdl3_event(&event)` does the same for
  `SDL_EVENT_GAMEPAD_BUTTON_DOWN` and `UP`, and `spo_face_button` for
  `SDL_GetGamepadButton`. A host with its own controller mapping, such as
  Starlet, calls `spo_face_button(sdl_button)` before that mapping or checks
  `spo_face_buttons_swapped()`.

While the option is Swapped, `spo_face_button(n)` exchanges 0 with 1 and 2 with
3. It returns any other number unchanged, and every number while the option is As
set. Any thread may call it.

Raw joystick reads (`SDL_JoystickGetButton`, `SDL_JOYBUTTONDOWN` and
`SDL_JOYBUTTONUP` events) are not changed.

## Sampling

On Linux, a nice-19 thread reads `/proc` and `/sys` once a second. The render
thread uses the latest values without waiting. With
`SPO_INIT_NO_SAMPLER_THREAD` there is no thread: call `spo_sample()` from your
own, and stop before `spo_shutdown()`.

GPU load comes from the devfreq `load` file. Where that file is missing, as on the
H700, it comes from the GPU_ACTIVE hardware counter of the Mali driver
(`/dev/mali0`, kbase 11.0 to 11.33). When neither works, the Show tab lists it as
"Not available".

## Overlay items

A row shows when one of its values is on. Each value has a fixed column. Rows
follow MangoHud's order.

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

`power` needs the battery's current. AmberELEC, ROCKNIX and spruceOS reported it on
the devices tested; the H700 kernels (muOS, KNULLI) don't. It reads `--` while
charging.

Presets: Off, FPS, Basic (FPS and frame time), Graph (adds the graph, CPU load
and GPU load) and Full (everything available). `spo_overlay_get` reports the
preset that matches the toggles, or `custom` when none does; `spo_overlay_set`
takes `items` and derives both.

## Second screen

On a handheld with two display panels the overlay and its menu go to the second
screen. This needs `src/sdl2.c`, which SDL2 ports already compile for
`spo_handle_sdl_event`, and an SDL window with a GL context on the thread that
calls `spo_init`. The port's own code doesn't change.

**SDL3 hosts** use `src/sdl3.c`, which contains only the second screen. CMake
compiles it into `spo::static` when `SPO_BUILD_SDL3` is on, the default when
`SDL3::SDL3` is already a target. Pass every event to
`spo_handle_sdl3_screen_event`, and keep mapping controller events to
`spo_handle_input`, `spo_handle_axis` and `spo_input_sync`. Under the SDL3 shim
(video driver `sdl2`), detection reads `SDL3SHIM_SDL2_VIDEODRIVER`.

**Detection** needs the Wayland or X11 SDL driver, and either two connected
internal panels in `/sys/class/drm` (DSI, eDP, LVDS or DPI, so HDMI doesn't
count) or `DEVICE_HAS_DUAL_SCREEN` set to `Y`, `true` or `1`.
`SPO_SECOND_SCREEN=off` turns the second screen off. `force` skips detection and
the display check below.

**The window** opens when something is first shown. Its title is `Secondary`
(change it with `SPO_SCREEN_TITLE`), so a compositor rule can send it to the
other output. If SDL doesn't report it on another display than the game's within
three seconds, it closes and the overlay stays over the game. When only the
overlay uses the screen and has nothing to show for 1.5 s, the window closes;
opening it again takes about 5 to 30 ms.

**Threads:** the window has its own thread and GL context, which shares objects
with the game's. The game thread lays the overlay out and copies the mesh at most
every 33 ms. The screen's thread draws at 10 Hz, or 30 Hz with the menu open, and
the game never waits for it.

**Output power:** before it opens the window, the library asks sway which outputs
are powered off (`SWAYSOCK`, else `sway-ipc.*.sock` in `XDG_RUNTIME_DIR`). A small
detached process turns those off again with `output NAME power off` when the
window closes or the game ends, also after a crash.

**Input:** the pad works as usual. On a touch screen, a tap acts on the tab or row
under it, a drag over the rows scrolls, and a tap outside the panel closes the
menu. The Overlay tab gets a Screen row, saved as `screen=0` (Second) or
`screen=1` (Game) in `[spo]`.

A port can draw its own content there:

```c
spo_screen_desc d = {sizeof d, 0, draw, touch, user, 30};
if (spo_screen_open(&d) == SPO_OK) { /* draw runs on the screen's thread */ }
```

- `draw(info, user)` runs with the screen's context current. The target is cleared
  before it and the overlay drawn after it. It can use textures and buffers of the
  game's context; call `glFlush` on the game side after writing them.
- Call `spo_screen_invalidate()` when there is something new to draw. `max_hz` caps
  the rate.
- `touch(finger, phase, x, y, user)` gets `SPO_TOUCH_DOWN`, `MOVE` and `UP` with x
  and y from 0 to 1, on the thread that calls `spo_handle_sdl_event`. It isn't
  called while the menu is open.
- `spo_screen_info_get` reports the size, and `SPO_SCREEN_TOUCH` once a touch has
  arrived.
- `SPO_SCREEN_NO_OVERLAY` keeps the overlay on the game screen.
- `SPO_UNSUPPORTED` from `spo_screen_open` or `spo_screen_info_get` means there is
  no second screen, so draw on the game screen.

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

Saves are atomic: a temporary file is written, then renamed over the old one.
The port has to create the directory.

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
`SDL_WaitEvent` and `SDL_WaitEventTimeout`.

- The first swap with a current context initialises the overlay on that window.
  Later swaps on the same window and thread draw it into the default framebuffer
  before the real swap.
- Events the overlay consumes never reach the application.
- While the menu is open, `SDL_GameControllerGetButton`,
  `SDL_GameControllerGetAxis` and `SDL_GetKeyboardState` report nothing.
- An `SDL_Renderer` that doesn't draw with OpenGL or GLES gets no overlay, and the
  shim says so on stderr.
- Applications that read events with `SDL_PeepEvents` are not covered, also not by
  [Face buttons](#face-buttons).

| Variable | Use |
| --- | --- |
| `SPO_CONFIG` | Config file path. Unset keeps settings in memory. |
| `SPO_SETTINGS` | Settings file, below. |
| `SPO_PORT_NAME`, `SPO_PORT_VERSION` | Shown on the About tab. |
| `SPO_PORT_AUTHOR` | Shows "Port by <author>" for 5 seconds at start and on the About tab. |

## Settings file

A port that uses the shim declares its own tabs and options in an ini file named by
`SPO_SETTINGS`. Each `[page key]` is a tab and each `[option page.key]` a row. The
limits under [Settings](#settings) apply.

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

A launcher can read a saved value like this. An empty result means the default:

```sh
msaa=$(awk -F= '/^\[/{s=$0} s=="[port.graphics]" && $1=="msaa"{print $2}' conf/overlay.ini)
```

## Colours

The colours are MangoHud's.

- FPS is red below `fps_low`, yellow below `fps_high` and green from there.
  Rates within 2% of a threshold count as reaching it, so 59.94 is green. The
  defaults are 30 and 60. `spo_target_fps_set(t)` sets them to t/2 and t; 0
  restores the values from the ini.
- A colour change shows after the new colour has held for a second. For the first
  second the colour is white.
- Frame time and 1% low are not coloured.
- The graph is one colour. Its scale is twice the frame time at `fps_high`,
  and a line marks that frame time.
- CPU and GPU load turn yellow from 60% and red from 90%. Temperature, RAM
  and battery are not coloured.

## GL state

`spo_init` creates three buffers used in turn, one shader and a 256×256 atlas.
The atlas holds one font size and the menu's controller glyphs, and is uploaded
again when the size changes. A changed mesh goes into the buffer drawn three
frames earlier. The frame graph comes from a uniform array.

Each frame saves this state, draws once and restores it:

- program, texture unit 0 and its sampler;
- buffers, VAO and vertex attributes; on ES3, uniform buffer binding 0;
- blend state, enables, viewport and color mask;
- unpack row length, skips and buffer.

The overlay draws into the bound framebuffer. End transform feedback,
conditional rendering and timer queries before `spo_frame`.
