# sbc-port-overlay

Settings menu and performance overlay for Linux ports on ARM handhelds
(muOS, KNULLI, ROCKNIX, Spruce, AmberELEC).

<p align="center"><img src="docs/images/overlay-galaxy.gif" alt="The overlay and its settings menu over gameplay on an RG40XX-H" width="640"></p>

<p align="center">
<img src="docs/images/overlay-menu.png" alt="The Show tab of the settings menu on an RG DS" width="320">
<img src="docs/images/overlay-full.png" alt="The Full preset over Animal Crossing on an RG DS" width="320">
</p>

- Tap Menu to open the settings menu. Firmware hotkeys that use Menu with
  another button keep working.
- The menu has the tabs Overlay, Show, one per port page, and About. L1 and R1
  switch tabs. Settings are saved per port when the menu closes.
- The overlay can show FPS, frame time, 1% low, a frame graph, CPU and GPU load,
  clocks, temperature, RAM, the game's memory, battery, charging, power draw,
  and counters and indicators from the port. Each has its own toggle, and the
  presets are Off, FPS, Basic, Graph and Full.
- Rows and colours follow MangoHud: FPS is red below 30, yellow below 60 and
  green above. CPU and GPU load turn yellow at 60% and red at 90%.
- On firmware that maps the face buttons by label, the overlay rewrites the
  mapping for the port, so SDL's A is always the bottom button. The Face buttons
  option swaps A with B and X with Y for one port. See
  [Face buttons](docs/api.md#face-buttons).
- On a handheld with two screens the overlay and its menu open on the second
  screen. The Overlay tab can move them back over the game.
- A preload shim adds the overlay to an SDL2 port that doesn't link the library,
  and an ini file can declare that port's settings.
- Each frame is one draw call with no allocations. A background thread reads the
  system's values once a second.

<p align="center"><img src="docs/images/overlay-second-screen.png" alt="Nookery on the top screen of an RG DS and the overlay on the lower screen" width="320"></p>

## Use in a port

```c
static void *resolve(const char *name, void *user) {
    return SDL_GL_GetProcAddress(name);
}

spo_config config = {0};
config.struct_size = sizeof(config);
config.abi_version = SPO_ABI_VERSION;
config.get_proc_address = resolve;
config.config_path = "conf/overlay.ini";
config.port_name = "My Port";
config.port_version = "1.0";
config.port_author = "Your name"; /* optional, shown at start and on the About tab */
spo_init(&config);

while (SDL_PollEvent(&event)) {
    if (!spo_handle_sdl_event(&event))
        handle_game_event(&event);
}
if (!spo_input_captured())
    poll_game_controller();

render_game();
spo_frame(width, height);
SDL_GL_SwapWindow(window);

/* on exit */
spo_config_save();
spo_shutdown();
```

See [docs/api.md](docs/api.md) for settings pages, counters, input without
SDL and threading.

## Build

```cmake
set(SPO_BUILD_SDL2 ON)
add_subdirectory(third_party/sbc-port-overlay)
target_link_libraries(my_port PRIVATE spo::static spo::sdl2)
```

For an SDL2 port that doesn't link the library, build the
[preload shim](docs/api.md#preload-shim) with `tools/build_preload.sh OUTPUT_DIR`
(needs Docker with ARM64 support) and start the port with
`LD_PRELOAD=libspo_preload.so`.

Tests: `cmake -S . -B build && cmake --build build && ctest --test-dir build`.

The [handheld development skill](https://github.com/Producdevity/sbc-handheld-development-skill)
helps AI coding agents build ports for these devices.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

MIT. The Spleen font is BSD-2-Clause.
