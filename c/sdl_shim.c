#if defined(__linux__)
#define _GNU_SOURCE
#endif
#include "sdl_shim.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#if defined(__APPLE__)
#include <pthread.h>
#elif defined(__linux__)
#include <sys/syscall.h>
#include <unistd.h>
#endif

/* SDL destroys the textures with their renderer, the renderer with its window, and everything in SDL_Quit. In Kraken, each of them can
 * live longer than the one it needs. So each holds the one it needs, and `users` counts who does. */
struct ksdl_window {
    SDL_Window *raw;
    SDL_MetalView metal_view;
    int users;
};

struct ksdl_renderer {
    SDL_Renderer *raw;
    SDL_Surface *owned_surface;
    bool is_software;
    ksdl_window *window;
    int users;
};

struct ksdl_texture {
    SDL_Texture *raw;
    ksdl_renderer *renderer;
    int32_t width;
    int32_t height;
};

struct ksdl_surface {
    SDL_Surface *raw;
};

struct ksdl_audio_stream {
    SDL_AudioStream *raw;
};

/* Before the first init, SDL takes each thread for the main one. */
bool ksdl_is_main_thread(void) {
#if defined(__APPLE__)
    return pthread_main_np() == 1;
#elif defined(__linux__)
    static _Thread_local int answer = -1;
    if (answer < 0) answer = syscall(SYS_gettid) == getpid();
    return answer == 1;
#else
    return SDL_IsMainThread();
#endif
}

/* Audio streams can be used in any task, so these are atomics. Surfaces don't count, SDL_Quit leaves them alone. */
static SDL_AtomicInt g_in_use;
static SDL_AtomicInt g_quit_wanted;

static void *new_handle(size_t size) {
    void *handle = calloc(1, size);
    if (handle == NULL) SDL_OutOfMemory();
    else SDL_AddAtomicInt(&g_in_use, 1);
    return handle;
}

static void quit_if_wanted(void) {
    if (SDL_GetAtomicInt(&g_in_use) == 0 && ksdl_is_main_thread() && SDL_CompareAndSwapAtomicInt(&g_quit_wanted, 1, 0)) SDL_Quit();
}

static void free_handle(void *handle) {
    free(handle);
    if (SDL_AddAtomicInt(&g_in_use, -1) == 1) quit_if_wanted();
}

static bool is_main_thread(void) {
    if (ksdl_is_main_thread()) return true;
    return SDL_SetError("windows only work in the main function, not in a task");
}

static uint32_t g_user_event_type = 0;

bool ksdl_init_video(void) {
    if (!is_main_thread()) return false;
    SDL_SetAtomicInt(&g_quit_wanted, 0);
    return SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
}

bool ksdl_init_audio(void) {
    SDL_SetAtomicInt(&g_quit_wanted, 0);
    return SDL_InitSubSystem(SDL_INIT_AUDIO);
}

bool ksdl_init_gamepad(void) {
    SDL_SetAtomicInt(&g_quit_wanted, 0);
    return SDL_InitSubSystem(SDL_INIT_GAMEPAD);
}

void ksdl_quit(void) {
    SDL_SetAtomicInt(&g_quit_wanted, 1);
    quit_if_wanted();
}

bool ksdl_set_hint(const char *name, const char *value) {
    return SDL_SetHint(name, value);
}

const char *ksdl_get_error(void) {
    const char *e = SDL_GetError();
    return e != NULL ? e : "";
}

int32_t ksdl_version(void) {
    return SDL_GetVersion();
}

const char *ksdl_platform(void) {
    const char *p = SDL_GetPlatform();
    return p != NULL ? p : "Unknown";
}

int32_t ksdl_cpu_count(void) {
    return SDL_GetNumLogicalCPUCores();
}

int32_t ksdl_ram_mb(void) {
    return SDL_GetSystemRAM();
}

int32_t ksdl_video_driver_count(void) {
    return SDL_GetNumVideoDrivers();
}

const char *ksdl_video_driver_name(int32_t index) {
    const char *name = SDL_GetVideoDriver(index);
    return name != NULL ? name : "";
}

uint64_t ksdl_ticks_ms(void) {
    return SDL_GetTicks();
}

uint64_t ksdl_ticks_ns(void) {
    return SDL_GetTicksNS();
}

int32_t ksdl_display_count(void) {
    int count = 0;
    SDL_DisplayID *ids = SDL_GetDisplays(&count);
    if (ids != NULL) SDL_free(ids);
    return count;
}

bool ksdl_display_info_at(int32_t index, ksdl_display_info *out) {
    if (index < 0) return false;
    memset(out, 0, sizeof(*out));
    int count = 0;
    SDL_DisplayID *ids = SDL_GetDisplays(&count);
    if (ids == NULL || index >= count) {
        if (ids != NULL) SDL_free(ids);
        return false;
    }
    SDL_DisplayID id = ids[index];
    SDL_free(ids);
    out->id = (uint32_t)id;
    out->name = SDL_GetDisplayName(id);
    out->scale = SDL_GetDisplayContentScale(id);
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(id);
    if (mode != NULL) {
        out->width = mode->w;
        out->height = mode->h;
        out->refresh_rate = mode->refresh_rate;
    }
    return true;
}

bool ksdl_has_clipboard_text(void) {
    return SDL_HasClipboardText();
}

bool ksdl_set_clipboard_text(const char *text) {
    return SDL_SetClipboardText(text);
}

char *ksdl_get_clipboard_text(void) {
    /* Without a window system, SDL gives an empty text. That is a failure, and no empty clipboard. */
    if (!SDL_WasInit(SDL_INIT_VIDEO)) {
        SDL_SetError("call init_video first");
        return NULL;
    }
    return SDL_GetClipboardText();
}

void ksdl_free_str(char *ptr) {
    if (ptr != NULL) SDL_free(ptr);
}

bool ksdl_show_cursor(void) {
    return SDL_ShowCursor();
}

bool ksdl_hide_cursor(void) {
    return SDL_HideCursor();
}

uint32_t ksdl_mouse_state(float *x, float *y) {
    return (uint32_t)SDL_GetMouseState(x, y);
}

bool ksdl_is_scancode_down(int32_t scancode) {
    int count = 0;
    const bool *state = SDL_GetKeyboardState(&count);
    if (state == NULL || scancode < 0 || scancode >= count) return false;
    return state[scancode];
}

const char *ksdl_key_name(int32_t keycode) {
    const char *name = SDL_GetKeyName((SDL_Keycode)keycode);
    return name != NULL ? name : "";
}

int32_t ksdl_gamepad_count(void) {
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (ids != NULL) SDL_free(ids);
    return count;
}

uint32_t ksdl_gamepad_id_at(int32_t index) {
    if (index < 0) return 0;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (ids == NULL || index >= count) {
        if (ids != NULL) SDL_free(ids);
        return 0;
    }
    uint32_t id = (uint32_t)ids[index];
    SDL_free(ids);
    return id;
}

static SDL_WindowFlags map_window_flags(uint32_t flags) {
    SDL_WindowFlags out = 0;
    if (flags & KSDL_WIN_FULLSCREEN) out |= SDL_WINDOW_FULLSCREEN;
    if (flags & KSDL_WIN_OPENGL) out |= SDL_WINDOW_OPENGL;
    if (flags & KSDL_WIN_HIDDEN) out |= SDL_WINDOW_HIDDEN;
    if (flags & KSDL_WIN_BORDERLESS) out |= SDL_WINDOW_BORDERLESS;
    if (flags & KSDL_WIN_RESIZABLE) out |= SDL_WINDOW_RESIZABLE;
    if (flags & KSDL_WIN_HIGH_DPI) out |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (flags & KSDL_WIN_ALWAYS_ON_TOP) out |= SDL_WINDOW_ALWAYS_ON_TOP;
    if (flags & KSDL_WIN_METAL) out |= SDL_WINDOW_METAL;
    if (flags & KSDL_WIN_VULKAN) out |= SDL_WINDOW_VULKAN;
    return out;
}

ksdl_window *ksdl_create_window(const char *title, int32_t w, int32_t h, uint32_t flags) {
    if (!is_main_thread()) return NULL;
    SDL_Window *raw = SDL_CreateWindow(title, w, h, map_window_flags(flags));
    if (raw == NULL) return NULL;
    ksdl_window *win = (ksdl_window *)new_handle(sizeof(ksdl_window));
    if (win == NULL) {
        SDL_DestroyWindow(raw);
        return NULL;
    }
    win->raw = raw;
    win->users = 1;
    return win;
}

void ksdl_destroy_window(ksdl_window *win) {
    if (--win->users > 0) return;
    if (win->metal_view != NULL) SDL_Metal_DestroyView(win->metal_view);
    SDL_DestroyWindow(win->raw);
    free_handle(win);
}

uint32_t ksdl_window_id(ksdl_window *win) {
    return (uint32_t)SDL_GetWindowID(win->raw);
}

const char *ksdl_window_title(ksdl_window *win) {
    const char *t = SDL_GetWindowTitle(win->raw);
    return t != NULL ? t : "";
}

bool ksdl_window_set_title(ksdl_window *win, const char *title) {
    return SDL_SetWindowTitle(win->raw, title);
}

bool ksdl_window_size(ksdl_window *win, int32_t *w, int32_t *h) {
    return SDL_GetWindowSize(win->raw, w, h);
}

bool ksdl_window_pixel_size(ksdl_window *win, int32_t *w, int32_t *h) {
    return SDL_GetWindowSizeInPixels(win->raw, w, h);
}

float ksdl_window_display_scale(ksdl_window *win) {
    return SDL_GetWindowDisplayScale(win->raw);
}

bool ksdl_window_set_size(ksdl_window *win, int32_t w, int32_t h) {
    return SDL_SetWindowSize(win->raw, w, h);
}

bool ksdl_window_set_min_size(ksdl_window *win, int32_t w, int32_t h) {
    return SDL_SetWindowMinimumSize(win->raw, w, h);
}

bool ksdl_window_position(ksdl_window *win, int32_t *x, int32_t *y) {
    return SDL_GetWindowPosition(win->raw, x, y);
}

bool ksdl_window_set_position(ksdl_window *win, int32_t x, int32_t y) {
    return SDL_SetWindowPosition(win->raw, x, y);
}

bool ksdl_window_set_fullscreen(ksdl_window *win, bool fullscreen) {
    return SDL_SetWindowFullscreen(win->raw, fullscreen);
}

bool ksdl_window_set_bordered(ksdl_window *win, bool bordered) {
    return SDL_SetWindowBordered(win->raw, bordered);
}

bool ksdl_window_set_opacity(ksdl_window *win, float opacity) {
    return SDL_SetWindowOpacity(win->raw, opacity);
}

bool ksdl_window_show(ksdl_window *win) {
    return SDL_ShowWindow(win->raw);
}

bool ksdl_window_hide(ksdl_window *win) {
    return SDL_HideWindow(win->raw);
}

bool ksdl_window_minimize(ksdl_window *win) {
    return SDL_MinimizeWindow(win->raw);
}

bool ksdl_window_maximize(ksdl_window *win) {
    return SDL_MaximizeWindow(win->raw);
}

bool ksdl_window_restore(ksdl_window *win) {
    return SDL_RestoreWindow(win->raw);
}

bool ksdl_window_raise(ksdl_window *win) {
    return SDL_RaiseWindow(win->raw);
}

bool ksdl_window_start_text_input(ksdl_window *win) {
    return SDL_StartTextInput(win->raw);
}

bool ksdl_window_stop_text_input(ksdl_window *win) {
    return SDL_StopTextInput(win->raw);
}

void *ksdl_window_metal_layer(ksdl_window *win) {
    if (win->metal_view == NULL) {
        win->metal_view = SDL_Metal_CreateView(win->raw);
        if (win->metal_view == NULL) return NULL;
    }
    return SDL_Metal_GetLayer(win->metal_view);
}

ksdl_renderer *ksdl_create_renderer(ksdl_window *win, const char *driver_name) {
    const char *drv = (driver_name != NULL && driver_name[0] != '\0') ? driver_name : NULL;
    SDL_Renderer *raw = SDL_CreateRenderer(win->raw, drv);
    if (raw == NULL) return NULL;
    ksdl_renderer *ren = (ksdl_renderer *)new_handle(sizeof(ksdl_renderer));
    if (ren == NULL) {
        SDL_DestroyRenderer(raw);
        return NULL;
    }
    ren->raw = raw;
    ren->users = 1;
    ren->window = win;
    const char *name = SDL_GetRendererName(raw);
    ren->is_software = name != NULL && strcmp(name, SDL_SOFTWARE_RENDERER) == 0;
    win->users++;
    return ren;
}

ksdl_renderer *ksdl_create_software_renderer(int32_t w, int32_t h) {
    SDL_Surface *surf = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (surf == NULL) return NULL;
    SDL_Renderer *raw = SDL_CreateSoftwareRenderer(surf);
    if (raw == NULL) {
        SDL_DestroySurface(surf);
        return NULL;
    }
    ksdl_renderer *ren = (ksdl_renderer *)new_handle(sizeof(ksdl_renderer));
    if (ren == NULL) {
        SDL_DestroyRenderer(raw);
        SDL_DestroySurface(surf);
        return NULL;
    }
    ren->raw = raw;
    ren->users = 1;
    ren->owned_surface = surf;
    ren->is_software = true;
    return ren;
}

void ksdl_destroy_renderer(ksdl_renderer *ren) {
    if (--ren->users > 0) return;
    SDL_DestroyRenderer(ren->raw);
    SDL_DestroySurface(ren->owned_surface);
    if (ren->window != NULL) ksdl_destroy_window(ren->window);
    free_handle(ren);
}

const char *ksdl_renderer_name(ksdl_renderer *ren) {
    const char *n = SDL_GetRendererName(ren->raw);
    return n != NULL ? n : "";
}

bool ksdl_renderer_output_size(ksdl_renderer *ren, int32_t *w, int32_t *h) {
    return SDL_GetCurrentRenderOutputSize(ren->raw, w, h);
}

bool ksdl_renderer_set_vsync(ksdl_renderer *ren, int32_t vsync) {
    return SDL_SetRenderVSync(ren->raw, vsync);
}

bool ksdl_renderer_set_color(ksdl_renderer *ren, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return SDL_SetRenderDrawColor(ren->raw, r, g, b, a);
}

bool ksdl_renderer_set_blend(ksdl_renderer *ren, int32_t mode) {
    SDL_BlendMode m = SDL_BLENDMODE_NONE;
    switch (mode) {
        case 1: m = SDL_BLENDMODE_BLEND; break;
        case 2: m = SDL_BLENDMODE_ADD; break;
        case 3: m = SDL_BLENDMODE_MOD; break;
        case 4: m = SDL_BLENDMODE_MUL; break;
        default: m = SDL_BLENDMODE_NONE; break;
    }
    return SDL_SetRenderDrawBlendMode(ren->raw, m);
}

bool ksdl_renderer_clear(ksdl_renderer *ren) {
    return SDL_RenderClear(ren->raw);
}

bool ksdl_renderer_present(ksdl_renderer *ren) {
    return SDL_RenderPresent(ren->raw);
}

/* The software renderer turns each number into a whole one and adds the viewport to it, without a check. So nothing larger than this
 * gets there. What lies further out can't be seen: a viewport starts at most MOST_OFFSET away, and a target has 65536 pixels at most. */
#define MOST_OFFSET 1000000
#define MOST_PLACE 4000000.0f

static bool are_numbers(float a, float b, float c, float d) {
    if (isfinite(a) && isfinite(b) && isfinite(c) && isfinite(d)) return true;
    return SDL_SetError("a place or a size isn't a number");
}

/* Something that isn't a number isn't near. */
static bool is_near(float a) {
    return fabsf(a) <= MOST_PLACE;
}

static bool are_near(float a, float b, float c, float d) {
    return is_near(a) && is_near(b) && is_near(c) && is_near(d);
}

static float nearest(double a) {
    return (float)SDL_clamp(a, (double)-MOST_PLACE, (double)MOST_PLACE);
}

/* Moves the sides that are too far out. They can't be seen, and what can be seen stays where it is. */
static bool bring_nearer(const ksdl_renderer *ren, SDL_FRect *r) {
    if (!are_numbers(r->x, r->y, r->w, r->h)) return false;
    if (!ren->is_software) return true;
    float right = nearest((double)r->x + r->w), bottom = nearest((double)r->y + r->h);
    r->x = nearest(r->x);
    r->y = nearest(r->y);
    r->w = right - r->x;
    r->h = bottom - r->y;
    return true;
}

bool ksdl_renderer_fill_rect(ksdl_renderer *ren, float x, float y, float w, float h) {
    SDL_FRect r = {x, y, w, h};
    if (!are_near(x, y, w, h) && !bring_nearer(ren, &r)) return false;
    return SDL_RenderFillRect(ren->raw, &r);
}

bool ksdl_renderer_draw_rect(ksdl_renderer *ren, float x, float y, float w, float h) {
    SDL_FRect r = {x, y, w, h};
    if (!are_near(x, y, w, h) && !bring_nearer(ren, &r)) return false;
    return SDL_RenderRect(ren->raw, &r);
}

/* Cuts the line from `from` to `from + by` at MOST_PLACE, in one direction. `start` and `end` say which part of it is left. */
static bool cut_line(double from, double by, double *start, double *end) {
    if (by == 0.0) return from >= (double)-MOST_PLACE && from <= (double)MOST_PLACE;
    double one = ((double)-MOST_PLACE - from) / by, other = ((double)MOST_PLACE - from) / by;
    *start = SDL_max(*start, SDL_min(one, other));
    *end = SDL_min(*end, SDL_max(one, other));
    return *start <= *end;
}

bool ksdl_renderer_draw_line(ksdl_renderer *ren, float x1, float y1, float x2, float y2) {
    if (are_near(x1, y1, x2, y2)) return SDL_RenderLine(ren->raw, x1, y1, x2, y2);
    if (!are_numbers(x1, y1, x2, y2)) return false;
    if (ren->is_software) {
        double x = x1, y = y1, by_x = (double)x2 - x, by_y = (double)y2 - y, start = 0.0, end = 1.0;
        if (!cut_line(x, by_x, &start, &end) || !cut_line(y, by_y, &start, &end)) return true;
        x1 = nearest(x + start * by_x);
        y1 = nearest(y + start * by_y);
        x2 = nearest(x + end * by_x);
        y2 = nearest(y + end * by_y);
    }
    return SDL_RenderLine(ren->raw, x1, y1, x2, y2);
}

bool ksdl_renderer_draw_point(ksdl_renderer *ren, float x, float y) {
    if (!is_near(x) || !is_near(y)) {
        if (!are_numbers(x, y, 0.0f, 0.0f)) return false;
        if (ren->is_software) return true;
    }
    return SDL_RenderPoint(ren->raw, x, y);
}

static bool is_area(int32_t x, int32_t y, int32_t w, int32_t h) {
    if (x >= -MOST_OFFSET && x <= MOST_OFFSET && y >= -MOST_OFFSET && y <= MOST_OFFSET && w >= 0 && w <= MOST_OFFSET && h >= 0 && h <= MOST_OFFSET) return true;
    return SDL_SetError("a viewport or a clip starts at most 1000000 pixels away, and its width and height are between 0 and 1000000");
}

bool ksdl_renderer_set_viewport(ksdl_renderer *ren, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (!is_area(x, y, w, h)) return false;
    SDL_Rect r = {x, y, w, h};
    return SDL_SetRenderViewport(ren->raw, &r);
}

bool ksdl_renderer_reset_viewport(ksdl_renderer *ren) {
    return SDL_SetRenderViewport(ren->raw, NULL);
}

bool ksdl_renderer_set_clip(ksdl_renderer *ren, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (!is_area(x, y, w, h)) return false;
    SDL_Rect r = {x, y, w, h};
    return SDL_SetRenderClipRect(ren->raw, &r);
}

bool ksdl_renderer_clear_clip(ksdl_renderer *ren) {
    return SDL_SetRenderClipRect(ren->raw, NULL);
}

static ksdl_surface *surface_of(SDL_Surface *raw) {
    if (raw == NULL) return NULL;
    ksdl_surface *surf = (ksdl_surface *)malloc(sizeof(ksdl_surface));
    if (surf == NULL) {
        SDL_OutOfMemory();
        SDL_DestroySurface(raw);
        return NULL;
    }
    surf->raw = raw;
    return surf;
}

/* Takes `any` and gives its pixels as RGBA. */
static ksdl_surface *rgba_surface_of(SDL_Surface *any) {
    if (any == NULL) return NULL;
    if (any->format == SDL_PIXELFORMAT_RGBA32) return surface_of(any);
    SDL_Surface *rgba = SDL_ConvertSurface(any, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(any);
    return surface_of(rgba);
}

ksdl_surface *ksdl_renderer_read(ksdl_renderer *ren) {
    return rgba_surface_of(SDL_RenderReadPixels(ren->raw, NULL));
}

ksdl_texture *ksdl_create_texture(ksdl_renderer *ren, int32_t w, int32_t h) {
    SDL_Texture *raw = SDL_CreateTexture(ren->raw, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (raw == NULL) return NULL;
    SDL_SetTextureBlendMode(raw, SDL_BLENDMODE_BLEND);
    ksdl_texture *tex = (ksdl_texture *)new_handle(sizeof(ksdl_texture));
    if (tex == NULL) {
        SDL_DestroyTexture(raw);
        return NULL;
    }
    tex->raw = raw;
    tex->width = w;
    tex->height = h;
    tex->renderer = ren;
    ren->users++;
    return tex;
}

void ksdl_destroy_texture(ksdl_texture *tex) {
    SDL_DestroyTexture(tex->raw);
    ksdl_destroy_renderer(tex->renderer);
    free_handle(tex);
}

bool ksdl_texture_update_rgba(ksdl_texture *tex, const uint8_t *pixels, size_t len) {
    if (len != (size_t)tex->width * 4 * (size_t)tex->height) return SDL_SetError("a texture needs exactly width * height * 4 bytes");
    return SDL_UpdateTexture(tex->raw, NULL, pixels, tex->width * 4);
}

bool ksdl_texture_set_alpha(ksdl_texture *tex, uint8_t alpha) {
    return SDL_SetTextureAlphaMod(tex->raw, alpha);
}

bool ksdl_texture_set_color_mod(ksdl_texture *tex, uint8_t r, uint8_t g, uint8_t b) {
    return SDL_SetTextureColorMod(tex->raw, r, g, b);
}

/* If a texture is turned, or larger than its size and partly outside, the software renderer first makes a picture of all of it, also of
 * what nobody sees. One wrong number would take all the memory. So from CUT_PIXELS on, only the part that can be seen is drawn, and with
 * more than MOST_PIXELS even then, it's an error. */
#define CUT_PIXELS 16777216.0
#define MOST_PIXELS 67108864.0

static bool is_too_large(void) {
    return SDL_SetError("the place for the texture is too large for the software renderer");
}

/* Keeps the whole pixels of the texture that lie between `first` and `last`, and one more on each side, because they blend into each other. */
static void keep_visible(float *from, float *from_size, float *to, float *to_size, double first, double last) {
    double scale = (double)*to_size / *from_size;
    double start = SDL_max(SDL_floor((first - *to) / scale) - 1.0, 0.0);
    double end = SDL_min(SDL_ceil((last - *to) / scale) + 1.0, (double)*from_size);
    *from += (float)start;
    *from_size = (float)(end - start);
    *to += (float)(start * scale);
    *to_size = (float)((end - start) * scale);
}

static bool draw_flat(ksdl_renderer *ren, ksdl_texture *tex, SDL_FRect src, SDL_FRect dst) {
    if (ren->is_software) {
        SDL_FRect whole = {0.0f, 0.0f, (float)tex->width, (float)tex->height};
        SDL_Rect view;
        int width, height;
        if (dst.w <= 0.0f || dst.h <= 0.0f || !is_near(dst.x) || !is_near(dst.y)) return true;
        if (dst.w > MOST_PLACE || dst.h > MOST_PLACE) return is_too_large();
        if ((double)dst.w * dst.h > CUT_PIXELS) {
            /* Only a part that lies in the texture can be cut. SDL itself leaves out what doesn't. */
            if (!SDL_GetRectIntersectionFloat(&src, &whole, &src) || src.w < 1.0f || src.h < 1.0f) return true;
            if (!SDL_GetCurrentRenderOutputSize(ren->raw, &width, &height) || !SDL_GetRenderViewport(ren->raw, &view)) return false;
            double left = -(double)view.x, top = -(double)view.y;
            if (dst.x >= left + width || dst.y >= top + height || (double)dst.x + dst.w <= left || (double)dst.y + dst.h <= top) return true;
            keep_visible(&src.x, &src.w, &dst.x, &dst.w, left, left + width);
            keep_visible(&src.y, &src.h, &dst.y, &dst.h, top, top + height);
            if ((double)dst.w * dst.h > MOST_PIXELS) return is_too_large();
        }
    }
    return SDL_RenderTexture(ren->raw, tex->raw, &src, &dst);
}

bool ksdl_texture_draw(ksdl_renderer *ren, ksdl_texture *tex, float dx, float dy, float dw, float dh) {
    if (!are_numbers(dx, dy, dw, dh)) return false;
    SDL_FRect src = {0.0f, 0.0f, (float)tex->width, (float)tex->height};
    SDL_FRect dst = {dx, dy, dw, dh};
    return draw_flat(ren, tex, src, dst);
}

bool ksdl_texture_draw_ex(
    ksdl_renderer *ren,
    ksdl_texture *tex,
    float sx, float sy, float sw, float sh,
    float dx, float dy, float dw, float dh,
    double angle_deg,
    bool flip_h,
    bool flip_v
) {
    if (!are_numbers(sx, sy, sw, sh) || !are_numbers(dx, dy, dw, dh)) return false;
    if (!isfinite(angle_deg)) return SDL_SetError("the angle isn't a number");
    SDL_FRect src = {sx, sy, sw, sh};
    SDL_FRect dst = {dx, dy, dw, dh};
    SDL_FlipMode flip = SDL_FLIP_NONE;
    if (flip_h && flip_v) flip = (SDL_FlipMode)(SDL_FLIP_HORIZONTAL | SDL_FLIP_VERTICAL);
    else if (flip_h) flip = SDL_FLIP_HORIZONTAL;
    else if (flip_v) flip = SDL_FLIP_VERTICAL;
    double angle = fmod(angle_deg, 360.0);
    if (flip == SDL_FLIP_NONE && angle == 0.0) return draw_flat(ren, tex, src, dst);
    if (ren->is_software) {
        if (dw <= 0.0f || dh <= 0.0f || !is_near(dx) || !is_near(dy)) return true;
        double radians = angle * (SDL_PI_D / 180.0), across = fabs(cos(radians)), along = fabs(sin(radians));
        double width = (double)dw * across + (double)dh * along, height = (double)dw * along + (double)dh * across;
        if (SDL_max(width * height, (double)dw * dh) > MOST_PIXELS) return is_too_large();
    }
    return SDL_RenderTextureRotated(ren->raw, tex->raw, &src, &dst, angle, NULL, flip);
}

ksdl_surface *ksdl_create_surface_rgba(int32_t w, int32_t h) {
    return surface_of(SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32));
}

ksdl_surface *ksdl_surface_from_rgba(int32_t w, int32_t h, const uint8_t *pixels, size_t len) {
    size_t row = (size_t)w * 4;
    if (w < 1 || h < 1 || len != row * (size_t)h) {
        SDL_SetError("a surface needs exactly width * height * 4 bytes");
        return NULL;
    }
    ksdl_surface *surf = ksdl_create_surface_rgba(w, h);
    if (surf == NULL) return NULL;
    uint8_t *dst = (uint8_t *)surf->raw->pixels;
    for (int y = 0; y < h; y++) {
        memcpy(dst + (size_t)y * (size_t)surf->raw->pitch, pixels + (size_t)y * row, row);
    }
    return surf;
}

/* SDL takes the memory for the whole picture before it reads the pixels. A file of 54 bytes can say that it has billions of them. */
static bool has_its_pixels(SDL_IOStream *file) {
    uint8_t head[34];
    Sint64 size = SDL_GetIOSize(file);
    if (size < 0) return false;
    size_t got = SDL_ReadIO(file, head, sizeof(head));
    if (SDL_SeekIO(file, 0, SDL_IO_SEEK_SET) != 0) return false;
    memset(head + got, 0, sizeof(head) - got);
#define AT(i) ((uint32_t)head[i])
    bool is_old = (AT(14) | AT(15) << 8 | AT(16) << 16 | AT(17) << 24) == 12;
    if (got < (is_old ? 26 : 34)) return SDL_SetError("the file is too short for a BMP picture");
    double width = is_old ? (double)(AT(18) | AT(19) << 8) : (double)(int32_t)(AT(18) | AT(19) << 8 | AT(20) << 16 | AT(21) << 24);
    double height = is_old ? (double)(AT(20) | AT(21) << 8) : (double)(int32_t)(AT(22) | AT(23) << 8 | AT(24) << 16 | AT(25) << 24);
    double bits = is_old ? (double)(AT(24) | AT(25) << 8) : (double)(AT(28) | AT(29) << 8);
    uint32_t packing = is_old ? 0 : AT(30) | AT(31) << 8 | AT(32) << 16 | AT(33) << 24;
#undef AT
    if (height == -2147483648.0) return SDL_SetError("the height of the picture makes no sense");
    double pixels = fabs(width) * fabs(height);
    bool is_packed = packing == 1 || packing == 2;
    if (is_packed ? pixels > MOST_PIXELS : pixels * bits / 8.0 > (double)size) return SDL_SetError("the file is too short for the size of its picture");
    return true;
}

ksdl_surface *ksdl_surface_load_bmp(const char *path) {
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    if (file == NULL) return NULL;
    if (!has_its_pixels(file)) {
        SDL_CloseIO(file);
        return NULL;
    }
    return rgba_surface_of(SDL_LoadBMP_IO(file, true));
}

void ksdl_destroy_surface(ksdl_surface *surf) {
    SDL_DestroySurface(surf->raw);
    free(surf);
}

int32_t ksdl_surface_width(ksdl_surface *surf) {
    return surf->raw->w;
}

int32_t ksdl_surface_height(ksdl_surface *surf) {
    return surf->raw->h;
}

bool ksdl_surface_save_bmp(ksdl_surface *surf, const char *path) {
    return SDL_SaveBMP(surf->raw, path);
}

bool ksdl_surface_fill_rect(
    ksdl_surface *surf,
    int32_t x, int32_t y, int32_t w, int32_t h,
    uint8_t r, uint8_t g, uint8_t b, uint8_t a
) {
    SDL_Rect rect = {x, y, w, h};
    uint32_t color = SDL_MapSurfaceRGBA(surf->raw, r, g, b, a);
    return SDL_FillSurfaceRect(surf->raw, &rect, color);
}

bool ksdl_surface_blit(ksdl_surface *src, ksdl_surface *dst, int32_t dx, int32_t dy) {
    SDL_Rect r = {dx, dy, src->raw->w, src->raw->h};
    return SDL_BlitSurface(src->raw, NULL, dst->raw, &r);
}

bool ksdl_surface_is_tight(ksdl_surface *surf) {
    return surf->raw->pitch == surf->raw->w * 4;
}

const uint8_t *ksdl_surface_row(ksdl_surface *surf, int32_t y) {
    if (surf->raw->pixels == NULL || y < 0 || y >= surf->raw->h) {
        SDL_SetError("this surface has no pixels");
        return NULL;
    }
    return (const uint8_t *)surf->raw->pixels + (size_t)y * (size_t)surf->raw->pitch;
}

static void translate_event(const SDL_Event *ev, ksdl_event *out) {
    memset(out, 0, sizeof(*out));
    out->raw_type = ev->type;
    if (g_user_event_type != 0 && ev->type == g_user_event_type) {
        out->kind = KSDL_EV_USER;
        out->user_code = ev->user.code;
        return;
    }
    switch (ev->type) {
        case SDL_EVENT_QUIT:
            out->kind = KSDL_EV_QUIT;
            break;
        case SDL_EVENT_KEY_DOWN:
            out->kind = KSDL_EV_KEY_DOWN;
            out->window_id = (uint32_t)ev->key.windowID;
            out->keycode = (int32_t)ev->key.key;
            out->scancode = (int32_t)ev->key.scancode;
            out->keymod = (uint16_t)ev->key.mod;
            out->repeat = ev->key.repeat;
            break;
        case SDL_EVENT_KEY_UP:
            out->kind = KSDL_EV_KEY_UP;
            out->window_id = (uint32_t)ev->key.windowID;
            out->keycode = (int32_t)ev->key.key;
            out->scancode = (int32_t)ev->key.scancode;
            out->keymod = (uint16_t)ev->key.mod;
            break;
        case SDL_EVENT_TEXT_INPUT:
            out->kind = KSDL_EV_TEXT_INPUT;
            out->window_id = (uint32_t)ev->text.windowID;
            out->text = ev->text.text;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            out->kind = KSDL_EV_MOUSE_MOTION;
            out->window_id = (uint32_t)ev->motion.windowID;
            out->x = ev->motion.x;
            out->y = ev->motion.y;
            out->dx = ev->motion.xrel;
            out->dy = ev->motion.yrel;
            out->button = (int32_t)ev->motion.state;
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            out->kind = KSDL_EV_MOUSE_DOWN;
            out->window_id = (uint32_t)ev->button.windowID;
            out->button = (int32_t)ev->button.button;
            out->clicks = (int32_t)ev->button.clicks;
            out->x = ev->button.x;
            out->y = ev->button.y;
            break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            out->kind = KSDL_EV_MOUSE_UP;
            out->window_id = (uint32_t)ev->button.windowID;
            out->button = (int32_t)ev->button.button;
            out->clicks = (int32_t)ev->button.clicks;
            out->x = ev->button.x;
            out->y = ev->button.y;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            out->kind = KSDL_EV_MOUSE_WHEEL;
            out->window_id = (uint32_t)ev->wheel.windowID;
            out->dx = ev->wheel.x;
            out->dy = ev->wheel.y;
            break;
        case SDL_EVENT_WINDOW_RESIZED:
            out->kind = KSDL_EV_WIN_RESIZED;
            out->window_id = (uint32_t)ev->window.windowID;
            out->w = ev->window.data1;
            out->h = ev->window.data2;
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            out->kind = KSDL_EV_WIN_PIXEL_SIZE;
            out->window_id = (uint32_t)ev->window.windowID;
            out->w = ev->window.data1;
            out->h = ev->window.data2;
            break;
        case SDL_EVENT_WINDOW_MOVED:
            out->kind = KSDL_EV_WIN_MOVED;
            out->window_id = (uint32_t)ev->window.windowID;
            out->w = ev->window.data1;
            out->h = ev->window.data2;
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            out->kind = KSDL_EV_WIN_FOCUS_GAINED;
            out->window_id = (uint32_t)ev->window.windowID;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            out->kind = KSDL_EV_WIN_FOCUS_LOST;
            out->window_id = (uint32_t)ev->window.windowID;
            break;
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            out->kind = KSDL_EV_WIN_CLOSE;
            out->window_id = (uint32_t)ev->window.windowID;
            break;
        case SDL_EVENT_GAMEPAD_ADDED:
            out->kind = KSDL_EV_GAMEPAD_ADDED;
            out->device_id = (uint32_t)ev->gdevice.which;
            break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            out->kind = KSDL_EV_GAMEPAD_REMOVED;
            out->device_id = (uint32_t)ev->gdevice.which;
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            out->kind = KSDL_EV_GAMEPAD_BTN_DOWN;
            out->device_id = (uint32_t)ev->gbutton.which;
            out->button = (int32_t)ev->gbutton.button;
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_UP:
            out->kind = KSDL_EV_GAMEPAD_BTN_UP;
            out->device_id = (uint32_t)ev->gbutton.which;
            out->button = (int32_t)ev->gbutton.button;
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            out->kind = KSDL_EV_GAMEPAD_AXIS;
            out->device_id = (uint32_t)ev->gaxis.which;
            out->axis = (int32_t)ev->gaxis.axis;
            out->value = (int32_t)ev->gaxis.value;
            break;
        case SDL_EVENT_DROP_FILE:
            out->kind = KSDL_EV_DROP_FILE;
            out->window_id = (uint32_t)ev->drop.windowID;
            out->text = ev->drop.data;
            break;
        default:
            out->kind = KSDL_EV_OTHER;
            break;
    }
}

bool ksdl_poll_event(ksdl_event *out) {
    SDL_Event ev;
    if (!SDL_PollEvent(&ev)) return false;
    translate_event(&ev, out);
    return true;
}

bool ksdl_wait_event_timeout(int32_t timeout_ms, ksdl_event *out) {
    SDL_Event ev;
    if (!SDL_WaitEventTimeout(&ev, timeout_ms)) return false;
    translate_event(&ev, out);
    return true;
}

bool ksdl_push_quit(void) {
    SDL_Event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = SDL_EVENT_QUIT;
    return SDL_PushEvent(&ev);
}

bool ksdl_push_user_event(int32_t code) {
    if (g_user_event_type == 0) {
        g_user_event_type = SDL_RegisterEvents(1);
        if (g_user_event_type == (uint32_t)-1) {
            g_user_event_type = 0;
            return false;
        }
    }
    SDL_Event ev;
    memset(&ev, 0, sizeof(ev));
    ev.type = g_user_event_type;
    ev.user.code = code;
    return SDL_PushEvent(&ev);
}

ksdl_audio_stream *ksdl_create_audio_stream(
    int32_t src_rate, int32_t src_channels,
    int32_t dst_rate, int32_t dst_channels
) {
    SDL_AudioSpec src = {SDL_AUDIO_F32, src_channels, src_rate};
    SDL_AudioSpec dst = {SDL_AUDIO_F32, dst_channels, dst_rate};
    SDL_AudioStream *raw = SDL_CreateAudioStream(&src, &dst);
    if (raw == NULL) return NULL;
    ksdl_audio_stream *stream = (ksdl_audio_stream *)new_handle(sizeof(ksdl_audio_stream));
    if (stream == NULL) {
        SDL_DestroyAudioStream(raw);
        return NULL;
    }
    stream->raw = raw;
    return stream;
}

void ksdl_destroy_audio_stream(ksdl_audio_stream *stream) {
    SDL_DestroyAudioStream(stream->raw);
    free_handle(stream);
}

bool ksdl_audio_put_f32(ksdl_audio_stream *stream, const float *samples, size_t count) {
    if (count > INT32_MAX / sizeof(float)) return SDL_SetError("too many samples for one call");
    return SDL_PutAudioStreamData(stream->raw, samples, (int)(count * sizeof(float)));
}

bool ksdl_audio_flush(ksdl_audio_stream *stream) {
    return SDL_FlushAudioStream(stream->raw);
}

int32_t ksdl_audio_available_bytes(ksdl_audio_stream *stream) {
    return SDL_GetAudioStreamAvailable(stream->raw);
}

int32_t ksdl_audio_get_f32(ksdl_audio_stream *stream, float *out_samples, size_t max_count) {
    if (max_count > INT32_MAX / sizeof(float)) max_count = INT32_MAX / sizeof(float);
    int got = SDL_GetAudioStreamData(stream->raw, out_samples, (int)(max_count * sizeof(float)));
    return got < 0 ? -1 : got / (int32_t)sizeof(float);
}

bool ksdl_audio_clear(ksdl_audio_stream *stream) {
    return SDL_ClearAudioStream(stream->raw);
}

bool ksdl_audio_set_gain(ksdl_audio_stream *stream, float gain) {
    return SDL_SetAudioStreamGain(stream->raw, gain);
}

float ksdl_audio_get_gain(ksdl_audio_stream *stream) {
    return SDL_GetAudioStreamGain(stream->raw);
}
