/* SPDX-License-Identifier: MIT */
/* LD_PRELOAD shim for an SDL2 application (OpenGL, GLES or SDL_Renderer) that does not link the
   library.
   Environment: SPO_CONFIG (settings file path), SPO_SETTINGS (declaration file, see docs),
   SPO_PORT_NAME, SPO_PORT_VERSION. */
#define _GNU_SOURCE
#include "settings.h"
#include <SDL.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EXPORT __attribute__((visibility("default")))
#define GL_FRAMEBUFFER 0x8D40
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define NEXT(type, name)                                                                           \
    static type fn;                                                                                \
    if (!fn)                                                                                       \
    fn = (type)dlsym(RTLD_NEXT, name)

typedef void (*swap_fn)(SDL_Window *);
typedef void (*present_fn)(SDL_Renderer *);
typedef int (*flush_fn)(SDL_Renderer *);
typedef int (*poll_fn)(SDL_Event *);
typedef int (*wait_fn)(SDL_Event *, int);
typedef Uint8 (*button_fn)(SDL_GameController *, SDL_GameControllerButton);
typedef Sint16 (*axis_fn)(SDL_GameController *, SDL_GameControllerAxis);
typedef const Uint8 *(*keys_fn)(int *);

extern _Thread_local int spo_raw_buttons;

static SDL_Window *game_window;
static _Thread_local int depth;
static _Thread_local int presenting;
static pthread_t game_thread;
static enum { OVERLAY_UNTRIED, OVERLAY_ACTIVE, OVERLAY_FAILED } state;
static void (*get_integerv)(unsigned, int *);
static void (*bind_framebuffer)(unsigned, unsigned);

static void *resolve(const char *name, void *user) {
    (void)user;
    return SDL_GL_GetProcAddress(name);
}
static void save_config(void) {
    if (state == OVERLAY_ACTIVE && spo_config_dirty())
        spo_config_save();
}
static void start(SDL_Window *window) {
    spo_config config = {0};
    const char *settings = getenv("SPO_SETTINGS"), *name = getenv("SPO_PORT_NAME");
    state = OVERLAY_FAILED;
    get_integerv = (void (*)(unsigned, int *))SDL_GL_GetProcAddress("glGetIntegerv");
    bind_framebuffer = (void (*)(unsigned, unsigned))SDL_GL_GetProcAddress("glBindFramebuffer");
    if (!get_integerv || !bind_framebuffer)
        return;
    config.struct_size = sizeof(config);
    config.abi_version = SPO_ABI_VERSION;
    config.get_proc_address = resolve;
    config.config_path = getenv("SPO_CONFIG");
    config.port_name = name ? name : "Port";
    config.port_version = getenv("SPO_PORT_VERSION");
    config.port_author = getenv("SPO_PORT_AUTHOR");
    if (spo_init(&config) != SPO_OK)
        return;
    if (settings)
        spo_settings_load(settings);
    game_window = window;
    game_thread = pthread_self();
    atexit(save_config);
    state = OVERLAY_ACTIVE;
}
static void draw(SDL_Window *window) {
    if (state == OVERLAY_UNTRIED && SDL_GL_GetCurrentContext())
        start(window);
    if (state == OVERLAY_ACTIVE && window == game_window &&
        pthread_equal(pthread_self(), game_thread) && SDL_GL_GetCurrentContext()) {
        int w = 0, h = 0, fbo = 0;
        SDL_GL_GetDrawableSize(window, &w, &h);
        get_integerv(GL_FRAMEBUFFER_BINDING, &fbo);
        bind_framebuffer(GL_FRAMEBUFFER, 0);
        spo_frame((uint32_t)w, (uint32_t)h);
        bind_framebuffer(GL_FRAMEBUFFER, (unsigned)fbo);
    }
}
EXPORT void SDL_GL_SwapWindow(SDL_Window *window) {
    NEXT(swap_fn, "SDL_GL_SwapWindow");
    if (!presenting)
        draw(window);
    fn(window);
}
static int draws_with_gl(SDL_Renderer *renderer) {
    static SDL_Renderer *checked;
    static int gl;
    SDL_RendererInfo info;
    if (renderer != checked) {
        checked = renderer;
        gl = !SDL_GetRendererInfo(renderer, &info) && !strncmp(info.name, "opengl", 6);
        if (!gl)
            fprintf(stderr, "spo: no overlay, SDL_Renderer does not draw with OpenGL\n");
    }
    return gl;
}
/* SDL_RenderPresent swaps inside SDL, past SDL_GL_SwapWindow's hook. */
EXPORT void SDL_RenderPresent(SDL_Renderer *renderer) {
    NEXT(present_fn, "SDL_RenderPresent");
    if (renderer && draws_with_gl(renderer)) {
        flush_fn flush = (flush_fn)dlsym(RTLD_NEXT, "SDL_RenderFlush"); /* SDL 2.0.10 */
        SDL_Window *window;
        if (flush)
            flush(renderer);
        window = SDL_GL_GetCurrentWindow();
        if (window)
            draw(window);
    }
    presenting = 1;
    fn(renderer);
    presenting = 0;
}
/* An SDL build may route SDL_PollEvent through the exported SDL_WaitEventTimeout, which is
   hooked too; only the outermost call applies "Face buttons", since swapping twice undoes it. */
EXPORT int SDL_PollEvent(SDL_Event *event) {
    int r;
    NEXT(poll_fn, "SDL_PollEvent");
    depth++;
    while ((r = fn(event)) && event && state == OVERLAY_ACTIVE && spo_handle_sdl_event(event))
        ;
    depth--;
    if (r && !depth && state == OVERLAY_ACTIVE)
        spo_map_sdl_event(event);
    return r;
}
EXPORT int SDL_WaitEventTimeout(SDL_Event *event, int timeout) {
    int r;
    Uint32 end = SDL_GetTicks() + (Uint32)timeout;
    NEXT(wait_fn, "SDL_WaitEventTimeout");
    depth++;
    while ((r = fn(event, timeout)) && event && state == OVERLAY_ACTIVE &&
           spo_handle_sdl_event(event)) {
        if (timeout < 0)
            continue;
        if ((Sint32)(end - SDL_GetTicks()) <= 0) {
            r = 0;
            break;
        }
        timeout = (int)(end - SDL_GetTicks());
    }
    depth--;
    if (r && !depth && state == OVERLAY_ACTIVE)
        spo_map_sdl_event(event);
    return r;
}
EXPORT int SDL_WaitEvent(SDL_Event *event) {
    return SDL_WaitEventTimeout(event, -1);
}
/* Applications that read state instead of events must not see the controller while the menu is
   open. */
EXPORT Uint8 SDL_GameControllerGetButton(SDL_GameController *c, SDL_GameControllerButton b) {
    NEXT(button_fn, "SDL_GameControllerGetButton");
    if (state != OVERLAY_ACTIVE)
        return fn(c, b);
    if (spo_input_captured())
        return 0;
    return fn(c, spo_raw_buttons ? b : (SDL_GameControllerButton)spo_face_button((uint32_t)b));
}
EXPORT Sint16 SDL_GameControllerGetAxis(SDL_GameController *c, SDL_GameControllerAxis a) {
    NEXT(axis_fn, "SDL_GameControllerGetAxis");
    return state == OVERLAY_ACTIVE && spo_input_captured() ? 0 : fn(c, a);
}
EXPORT const Uint8 *SDL_GetKeyboardState(int *count) {
    static const Uint8 none[SDL_NUM_SCANCODES];
    const Uint8 *keys;
    NEXT(keys_fn, "SDL_GetKeyboardState");
    keys = fn(count);
    return state == OVERLAY_ACTIVE && spo_input_captured() ? none : keys;
}
