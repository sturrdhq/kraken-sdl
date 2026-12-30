#include "sdl_shim.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_metal.h>
#include <stdlib.h>
#include <string.h>

struct ksdl_window {
    SDL_Window *raw;
    SDL_MetalView metal_view;
};

struct ksdl_renderer {
    SDL_Renderer *raw;
    SDL_Surface *owned_surface;
};

struct ksdl_texture {
    SDL_Texture *raw;
};

struct ksdl_surface {
    SDL_Surface *raw;
};

struct ksdl_audio_stream {
    SDL_AudioStream *raw;
};

static uint32_t g_user_event_type = 0;

static void copy_cstr(char *dst, size_t cap, const char *src) {
    if (cap == 0) return;
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

bool ksdl_init(uint32_t flags) {
    return SDL_Init(flags);
}

bool ksdl_init_video(void) {
    return SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
}

bool ksdl_init_audio(void) {
    return SDL_InitSubSystem(SDL_INIT_AUDIO);
}

bool ksdl_init_gamepad(void) {
    return SDL_InitSubSystem(SDL_INIT_GAMEPAD);
}

void ksdl_quit(void) {
    SDL_Quit();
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

void ksdl_delay_ms(uint32_t ms) {
    SDL_Delay(ms);
}

int32_t ksdl_display_count(void) {
    int count = 0;
    SDL_DisplayID *ids = SDL_GetDisplays(&count);
    if (ids != NULL) SDL_free(ids);
    return count;
}

bool ksdl_display_info_at(int32_t index, ksdl_display_info *out) {
    if (out == NULL || index < 0) return false;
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
    copy_cstr(out->name, sizeof(out->name), SDL_GetDisplayName(id));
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
    SDL_Window *raw = SDL_CreateWindow(title, w, h, map_window_flags(flags));
    if (raw == NULL) return NULL;
    ksdl_window *win = (ksdl_window *)calloc(1, sizeof(ksdl_window));
    if (win == NULL) {
        SDL_DestroyWindow(raw);
        return NULL;
    }
    win->raw = raw;
    return win;
}

void ksdl_destroy_window(ksdl_window *win) {
    if (win == NULL) return;
    if (win->metal_view != NULL) {
        SDL_Metal_DestroyView(win->metal_view);
    }
    if (win->raw != NULL) {
        SDL_DestroyWindow(win->raw);
    }
    free(win);
}

uint32_t ksdl_window_id(ksdl_window *win) {
    return win ? (uint32_t)SDL_GetWindowID(win->raw) : 0;
}

const char *ksdl_window_title(ksdl_window *win) {
    const char *t = win ? SDL_GetWindowTitle(win->raw) : "";
    return t != NULL ? t : "";
}

bool ksdl_window_set_title(ksdl_window *win, const char *title) {
    return win && SDL_SetWindowTitle(win->raw, title);
}

bool ksdl_window_size(ksdl_window *win, int32_t *w, int32_t *h) {
    return win && SDL_GetWindowSize(win->raw, w, h);
}

bool ksdl_window_pixel_size(ksdl_window *win, int32_t *w, int32_t *h) {
    return win && SDL_GetWindowSizeInPixels(win->raw, w, h);
}

float ksdl_window_display_scale(ksdl_window *win) {
    return win ? SDL_GetWindowDisplayScale(win->raw) : 1.0f;
}

bool ksdl_window_set_size(ksdl_window *win, int32_t w, int32_t h) {
    return win && SDL_SetWindowSize(win->raw, w, h);
}

bool ksdl_window_set_min_size(ksdl_window *win, int32_t w, int32_t h) {
    return win && SDL_SetWindowMinimumSize(win->raw, w, h);
}

bool ksdl_window_position(ksdl_window *win, int32_t *x, int32_t *y) {
    return win && SDL_GetWindowPosition(win->raw, x, y);
}

bool ksdl_window_set_position(ksdl_window *win, int32_t x, int32_t y) {
    return win && SDL_SetWindowPosition(win->raw, x, y);
}

bool ksdl_window_set_fullscreen(ksdl_window *win, bool fullscreen) {
    return win && SDL_SetWindowFullscreen(win->raw, fullscreen);
}

bool ksdl_window_set_bordered(ksdl_window *win, bool bordered) {
    return win && SDL_SetWindowBordered(win->raw, bordered);
}

bool ksdl_window_set_opacity(ksdl_window *win, float opacity) {
    return win && SDL_SetWindowOpacity(win->raw, opacity);
}

bool ksdl_window_show(ksdl_window *win) {
    return win && SDL_ShowWindow(win->raw);
}

bool ksdl_window_hide(ksdl_window *win) {
    return win && SDL_HideWindow(win->raw);
}

bool ksdl_window_minimize(ksdl_window *win) {
    return win && SDL_MinimizeWindow(win->raw);
}

bool ksdl_window_maximize(ksdl_window *win) {
    return win && SDL_MaximizeWindow(win->raw);
}

bool ksdl_window_restore(ksdl_window *win) {
    return win && SDL_RestoreWindow(win->raw);
}

bool ksdl_window_raise(ksdl_window *win) {
    return win && SDL_RaiseWindow(win->raw);
}

bool ksdl_window_start_text_input(ksdl_window *win) {
    return win && SDL_StartTextInput(win->raw);
}

bool ksdl_window_stop_text_input(ksdl_window *win) {
    return win && SDL_StopTextInput(win->raw);
}

void *ksdl_window_metal_layer(ksdl_window *win) {
    if (win == NULL || win->raw == NULL) return NULL;
    if (win->metal_view == NULL) {
        win->metal_view = SDL_Metal_CreateView(win->raw);
        if (win->metal_view == NULL) return NULL;
    }
    return SDL_Metal_GetLayer(win->metal_view);
}

ksdl_renderer *ksdl_create_renderer(ksdl_window *win, const char *driver_name) {
    if (win == NULL) return NULL;
    const char *drv = (driver_name != NULL && driver_name[0] != '\0') ? driver_name : NULL;
    SDL_Renderer *raw = SDL_CreateRenderer(win->raw, drv);
    if (raw == NULL) return NULL;
    ksdl_renderer *ren = (ksdl_renderer *)calloc(1, sizeof(ksdl_renderer));
    if (ren == NULL) {
        SDL_DestroyRenderer(raw);
        return NULL;
    }
    ren->raw = raw;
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
    ksdl_renderer *ren = (ksdl_renderer *)calloc(1, sizeof(ksdl_renderer));
    if (ren == NULL) {
        SDL_DestroyRenderer(raw);
        SDL_DestroySurface(surf);
        return NULL;
    }
    ren->raw = raw;
    ren->owned_surface = surf;
    return ren;
}

void ksdl_destroy_renderer(ksdl_renderer *ren) {
    if (ren == NULL) return;
    if (ren->raw != NULL) SDL_DestroyRenderer(ren->raw);
    if (ren->owned_surface != NULL) SDL_DestroySurface(ren->owned_surface);
    free(ren);
}

const char *ksdl_renderer_name(ksdl_renderer *ren) {
    const char *n = ren ? SDL_GetRendererName(ren->raw) : "";
    return n != NULL ? n : "";
}

bool ksdl_renderer_output_size(ksdl_renderer *ren, int32_t *w, int32_t *h) {
    return ren && SDL_GetCurrentRenderOutputSize(ren->raw, w, h);
}

bool ksdl_renderer_set_vsync(ksdl_renderer *ren, int32_t vsync) {
    return ren && SDL_SetRenderVSync(ren->raw, vsync);
}

bool ksdl_renderer_set_color(ksdl_renderer *ren, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return ren && SDL_SetRenderDrawColor(ren->raw, r, g, b, a);
}

bool ksdl_renderer_set_blend(ksdl_renderer *ren, int32_t mode) {
    if (ren == NULL) return false;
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
    return ren && SDL_RenderClear(ren->raw);
}

bool ksdl_renderer_present(ksdl_renderer *ren) {
    return ren && SDL_RenderPresent(ren->raw);
}

bool ksdl_renderer_fill_rect(ksdl_renderer *ren, float x, float y, float w, float h) {
    if (ren == NULL) return false;
    SDL_FRect r = {x, y, w, h};
    return SDL_RenderFillRect(ren->raw, &r);
}

bool ksdl_renderer_draw_rect(ksdl_renderer *ren, float x, float y, float w, float h) {
    if (ren == NULL) return false;
    SDL_FRect r = {x, y, w, h};
    return SDL_RenderRect(ren->raw, &r);
}

bool ksdl_renderer_draw_line(ksdl_renderer *ren, float x1, float y1, float x2, float y2) {
    return ren && SDL_RenderLine(ren->raw, x1, y1, x2, y2);
}

bool ksdl_renderer_draw_point(ksdl_renderer *ren, float x, float y) {
    return ren && SDL_RenderPoint(ren->raw, x, y);
}

bool ksdl_renderer_set_viewport(ksdl_renderer *ren, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (ren == NULL) return false;
    SDL_Rect r = {x, y, w, h};
    return SDL_SetRenderViewport(ren->raw, &r);
}

bool ksdl_renderer_reset_viewport(ksdl_renderer *ren) {
    return ren && SDL_SetRenderViewport(ren->raw, NULL);
}

bool ksdl_renderer_set_clip(ksdl_renderer *ren, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (ren == NULL) return false;
    SDL_Rect r = {x, y, w, h};
    return SDL_SetRenderClipRect(ren->raw, &r);
}

bool ksdl_renderer_clear_clip(ksdl_renderer *ren) {
    return ren && SDL_SetRenderClipRect(ren->raw, NULL);
}

uint8_t *ksdl_renderer_read_rgba(ksdl_renderer *ren, int32_t *w, int32_t *h, size_t *out_len) {
    if (ren == NULL) return NULL;
    SDL_Surface *read = SDL_RenderReadPixels(ren->raw, NULL);
    if (read == NULL) return NULL;
    SDL_Surface *rgba = SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(read);
    if (rgba == NULL) return NULL;

    size_t row_bytes = (size_t)rgba->w * 4;
    size_t total = row_bytes * (size_t)rgba->h;
    uint8_t *buf = (uint8_t *)malloc(total);
    if (buf == NULL) {
        SDL_DestroySurface(rgba);
        return NULL;
    }
    const uint8_t *src = (const uint8_t *)rgba->pixels;
    for (int y = 0; y < rgba->h; y++) {
        memcpy(buf + (size_t)y * row_bytes, src + (size_t)y * (size_t)rgba->pitch, row_bytes);
    }
    *w = rgba->w;
    *h = rgba->h;
    *out_len = total;
    SDL_DestroySurface(rgba);
    return buf;
}

void ksdl_free_bytes(uint8_t *ptr) {
    if (ptr != NULL) free(ptr);
}

ksdl_texture *ksdl_create_texture(ksdl_renderer *ren, int32_t w, int32_t h) {
    if (ren == NULL) return NULL;
    SDL_Texture *raw = SDL_CreateTexture(ren->raw, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (raw == NULL) return NULL;
    SDL_SetTextureBlendMode(raw, SDL_BLENDMODE_BLEND);
    ksdl_texture *tex = (ksdl_texture *)calloc(1, sizeof(ksdl_texture));
    if (tex == NULL) {
        SDL_DestroyTexture(raw);
        return NULL;
    }
    tex->raw = raw;
    return tex;
}

void ksdl_destroy_texture(ksdl_texture *tex) {
    if (tex == NULL) return;
    if (tex->raw != NULL) SDL_DestroyTexture(tex->raw);
    free(tex);
}

bool ksdl_texture_update_rgba(ksdl_texture *tex, const uint8_t *pixels, int32_t pitch) {
    return tex && SDL_UpdateTexture(tex->raw, NULL, pixels, pitch);
}

bool ksdl_texture_set_alpha(ksdl_texture *tex, uint8_t alpha) {
    return tex && SDL_SetTextureAlphaMod(tex->raw, alpha);
}

bool ksdl_texture_set_color_mod(ksdl_texture *tex, uint8_t r, uint8_t g, uint8_t b) {
    return tex && SDL_SetTextureColorMod(tex->raw, r, g, b);
}

bool ksdl_texture_draw(ksdl_renderer *ren, ksdl_texture *tex, float dx, float dy, float dw, float dh) {
    if (ren == NULL || tex == NULL) return false;
    SDL_FRect dst = {dx, dy, dw, dh};
    return SDL_RenderTexture(ren->raw, tex->raw, NULL, &dst);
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
    if (ren == NULL || tex == NULL) return false;
    SDL_FRect src = {sx, sy, sw, sh};
    SDL_FRect dst = {dx, dy, dw, dh};
    SDL_FlipMode flip = SDL_FLIP_NONE;
    if (flip_h && flip_v) flip = (SDL_FlipMode)(SDL_FLIP_HORIZONTAL | SDL_FLIP_VERTICAL);
    else if (flip_h) flip = SDL_FLIP_HORIZONTAL;
    else if (flip_v) flip = SDL_FLIP_VERTICAL;
    return SDL_RenderTextureRotated(ren->raw, tex->raw, &src, &dst, angle_deg, NULL, flip);
}

ksdl_surface *ksdl_create_surface_rgba(int32_t w, int32_t h) {
    SDL_Surface *raw = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (raw == NULL) return NULL;
    ksdl_surface *surf = (ksdl_surface *)calloc(1, sizeof(ksdl_surface));
    if (surf == NULL) {
        SDL_DestroySurface(raw);
        return NULL;
    }
    surf->raw = raw;
    return surf;
}

ksdl_surface *ksdl_surface_from_rgba(int32_t w, int32_t h, const uint8_t *pixels) {
    ksdl_surface *surf = ksdl_create_surface_rgba(w, h);
    if (surf == NULL) return NULL;
    size_t row = (size_t)w * 4;
    uint8_t *dst = (uint8_t *)surf->raw->pixels;
    for (int y = 0; y < h; y++) {
        memcpy(dst + (size_t)y * (size_t)surf->raw->pitch, pixels + (size_t)y * row, row);
    }
    return surf;
}

ksdl_surface *ksdl_surface_load_bmp(const char *path) {
    SDL_Surface *loaded = SDL_LoadBMP(path);
    if (loaded == NULL) return NULL;
    SDL_Surface *rgba = SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(loaded);
    if (rgba == NULL) return NULL;
    ksdl_surface *surf = (ksdl_surface *)calloc(1, sizeof(ksdl_surface));
    if (surf == NULL) {
        SDL_DestroySurface(rgba);
        return NULL;
    }
    surf->raw = rgba;
    return surf;
}

void ksdl_destroy_surface(ksdl_surface *surf) {
    if (surf == NULL) return;
    if (surf->raw != NULL) SDL_DestroySurface(surf->raw);
    free(surf);
}

int32_t ksdl_surface_width(ksdl_surface *surf) {
    return surf ? surf->raw->w : 0;
}

int32_t ksdl_surface_height(ksdl_surface *surf) {
    return surf ? surf->raw->h : 0;
}

bool ksdl_surface_save_bmp(ksdl_surface *surf, const char *path) {
    return surf && SDL_SaveBMP(surf->raw, path);
}

bool ksdl_surface_fill_rect(
    ksdl_surface *surf,
    int32_t x, int32_t y, int32_t w, int32_t h,
    uint8_t r, uint8_t g, uint8_t b, uint8_t a
) {
    if (surf == NULL) return false;
    SDL_Rect rect = {x, y, w, h};
    uint32_t color = SDL_MapSurfaceRGBA(surf->raw, r, g, b, a);
    return SDL_FillSurfaceRect(surf->raw, &rect, color);
}

bool ksdl_surface_blit(ksdl_surface *src, ksdl_surface *dst, int32_t dx, int32_t dy) {
    if (src == NULL || dst == NULL) return false;
    SDL_Rect r = {dx, dy, src->raw->w, src->raw->h};
    return SDL_BlitSurface(src->raw, NULL, dst->raw, &r);
}

uint8_t *ksdl_surface_to_rgba(ksdl_surface *surf, size_t *out_len) {
    if (surf == NULL) return NULL;
    size_t row = (size_t)surf->raw->w * 4;
    size_t total = row * (size_t)surf->raw->h;
    uint8_t *buf = (uint8_t *)malloc(total);
    if (buf == NULL) return NULL;
    const uint8_t *src = (const uint8_t *)surf->raw->pixels;
    for (int y = 0; y < surf->raw->h; y++) {
        memcpy(buf + (size_t)y * row, src + (size_t)y * (size_t)surf->raw->pitch, row);
    }
    *out_len = total;
    return buf;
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
            copy_cstr(out->text, sizeof(out->text), ev->text.text);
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
            copy_cstr(out->text, sizeof(out->text), ev->drop.data);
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
    ksdl_audio_stream *stream = (ksdl_audio_stream *)calloc(1, sizeof(ksdl_audio_stream));
    if (stream == NULL) {
        SDL_DestroyAudioStream(raw);
        return NULL;
    }
    stream->raw = raw;
    return stream;
}

void ksdl_destroy_audio_stream(ksdl_audio_stream *stream) {
    if (stream == NULL) return;
    if (stream->raw != NULL) SDL_DestroyAudioStream(stream->raw);
    free(stream);
}

bool ksdl_audio_put_f32(ksdl_audio_stream *stream, const float *samples, int32_t count) {
    if (stream == NULL || count < 0) return false;
    return SDL_PutAudioStreamData(stream->raw, samples, count * (int32_t)sizeof(float));
}

bool ksdl_audio_flush(ksdl_audio_stream *stream) {
    return stream && SDL_FlushAudioStream(stream->raw);
}

int32_t ksdl_audio_available_bytes(ksdl_audio_stream *stream) {
    return stream ? SDL_GetAudioStreamAvailable(stream->raw) : 0;
}

int32_t ksdl_audio_get_f32(ksdl_audio_stream *stream, float *out_samples, int32_t max_count) {
    if (stream == NULL || max_count <= 0) return 0;
    int got = SDL_GetAudioStreamData(stream->raw, out_samples, max_count * (int32_t)sizeof(float));
    if (got <= 0) return 0;
    return got / (int32_t)sizeof(float);
}

bool ksdl_audio_clear(ksdl_audio_stream *stream) {
    return stream && SDL_ClearAudioStream(stream->raw);
}

bool ksdl_audio_set_gain(ksdl_audio_stream *stream, float gain) {
    return stream && SDL_SetAudioStreamGain(stream->raw, gain);
}

float ksdl_audio_get_gain(ksdl_audio_stream *stream) {
    return stream ? SDL_GetAudioStreamGain(stream->raw) : 1.0f;
}
