#ifndef KRAKEN_SDL_SHIM_H
#define KRAKEN_SDL_SHIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Opaque handles */
typedef struct ksdl_window ksdl_window;
typedef struct ksdl_renderer ksdl_renderer;
typedef struct ksdl_texture ksdl_texture;
typedef struct ksdl_surface ksdl_surface;
typedef struct ksdl_audio_stream ksdl_audio_stream;

/* Flattened event struct for clean Kraken FFI */
typedef struct {
    int32_t kind;
    uint32_t raw_type;
    uint32_t window_id;
    int32_t keycode;
    int32_t scancode;
    uint16_t keymod;
    bool repeat;
    int32_t button;
    int32_t clicks;
    float x;
    float y;
    float dx;
    float dy;
    int32_t w;
    int32_t h;
    uint32_t device_id;
    int32_t axis;
    int32_t value;
    int32_t user_code;
    /* Typed text or the path of a dropped file. Valid until the next event is read. */
    const char *text;
} ksdl_event;

typedef struct {
    uint32_t id;
    int32_t width;
    int32_t height;
    float refresh_rate;
    float scale;
    /* Belongs to SDL, and is valid as long as the display is there. */
    const char *name;
} ksdl_display_info;

/* Event kind constants */
enum {
    KSDL_EV_NONE = 0,
    KSDL_EV_QUIT = 1,
    KSDL_EV_KEY_DOWN = 2,
    KSDL_EV_KEY_UP = 3,
    KSDL_EV_TEXT_INPUT = 4,
    KSDL_EV_MOUSE_MOTION = 5,
    KSDL_EV_MOUSE_DOWN = 6,
    KSDL_EV_MOUSE_UP = 7,
    KSDL_EV_MOUSE_WHEEL = 8,
    KSDL_EV_WIN_RESIZED = 9,
    KSDL_EV_WIN_PIXEL_SIZE = 10,
    KSDL_EV_WIN_MOVED = 11,
    KSDL_EV_WIN_FOCUS_GAINED = 12,
    KSDL_EV_WIN_FOCUS_LOST = 13,
    KSDL_EV_WIN_CLOSE = 14,
    KSDL_EV_GAMEPAD_ADDED = 15,
    KSDL_EV_GAMEPAD_REMOVED = 16,
    KSDL_EV_GAMEPAD_BTN_DOWN = 17,
    KSDL_EV_GAMEPAD_BTN_UP = 18,
    KSDL_EV_GAMEPAD_AXIS = 19,
    KSDL_EV_DROP_FILE = 20,
    KSDL_EV_USER = 21,
    KSDL_EV_OTHER = 99
};

/* Window flag bitmask */
enum {
    KSDL_WIN_FULLSCREEN = 1 << 0,
    KSDL_WIN_OPENGL = 1 << 1,
    KSDL_WIN_HIDDEN = 1 << 2,
    KSDL_WIN_BORDERLESS = 1 << 3,
    KSDL_WIN_RESIZABLE = 1 << 4,
    KSDL_WIN_HIGH_DPI = 1 << 5,
    KSDL_WIN_ALWAYS_ON_TOP = 1 << 6,
    KSDL_WIN_METAL = 1 << 7,
    KSDL_WIN_VULKAN = 1 << 8
};

/* Init / System */
bool ksdl_init_video(void);
bool ksdl_init_audio(void);
bool ksdl_init_gamepad(void);
/* Waits until no window, renderer, texture and audio stream is left. */
void ksdl_quit(void);
bool ksdl_is_main_thread(void);
bool ksdl_set_hint(const char *name, const char *value);
const char *ksdl_get_error(void);
int32_t ksdl_version(void);
const char *ksdl_platform(void);
int32_t ksdl_cpu_count(void);
int32_t ksdl_ram_mb(void);
int32_t ksdl_video_driver_count(void);
const char *ksdl_video_driver_name(int32_t index);
uint64_t ksdl_ticks_ms(void);
uint64_t ksdl_ticks_ns(void);

/* Displays */
int32_t ksdl_display_count(void);
bool ksdl_display_info_at(int32_t index, ksdl_display_info *out);

/* Clipboard */
bool ksdl_has_clipboard_text(void);
bool ksdl_set_clipboard_text(const char *text);
char *ksdl_get_clipboard_text(void);
void ksdl_free_str(char *ptr);

/* Cursor & Keyboard/Mouse state */
bool ksdl_show_cursor(void);
bool ksdl_hide_cursor(void);
uint32_t ksdl_mouse_state(float *x, float *y);
bool ksdl_is_scancode_down(int32_t scancode);
const char *ksdl_key_name(int32_t keycode);
int32_t ksdl_gamepad_count(void);
uint32_t ksdl_gamepad_id_at(int32_t index);

/* Window. Windows, and renderers of windows, only work in the main thread. */
ksdl_window *ksdl_create_window(const char *title, int32_t w, int32_t h, uint32_t flags);
void ksdl_destroy_window(ksdl_window *win);
uint32_t ksdl_window_id(ksdl_window *win);
const char *ksdl_window_title(ksdl_window *win);
bool ksdl_window_set_title(ksdl_window *win, const char *title);
bool ksdl_window_size(ksdl_window *win, int32_t *w, int32_t *h);
bool ksdl_window_pixel_size(ksdl_window *win, int32_t *w, int32_t *h);
float ksdl_window_display_scale(ksdl_window *win);
bool ksdl_window_set_size(ksdl_window *win, int32_t w, int32_t h);
bool ksdl_window_set_min_size(ksdl_window *win, int32_t w, int32_t h);
bool ksdl_window_position(ksdl_window *win, int32_t *x, int32_t *y);
bool ksdl_window_set_position(ksdl_window *win, int32_t x, int32_t y);
bool ksdl_window_set_fullscreen(ksdl_window *win, bool fullscreen);
bool ksdl_window_set_bordered(ksdl_window *win, bool bordered);
bool ksdl_window_set_opacity(ksdl_window *win, float opacity);
bool ksdl_window_show(ksdl_window *win);
bool ksdl_window_hide(ksdl_window *win);
bool ksdl_window_minimize(ksdl_window *win);
bool ksdl_window_maximize(ksdl_window *win);
bool ksdl_window_restore(ksdl_window *win);
bool ksdl_window_raise(ksdl_window *win);
bool ksdl_window_start_text_input(ksdl_window *win);
bool ksdl_window_stop_text_input(ksdl_window *win);
/* Returns a CAMetalLayer* (on macOS) for connecting directly to WebGPU / Metal. */
void *ksdl_window_metal_layer(ksdl_window *win);

/* Renderer (window-backed or offscreen software-backed) */
ksdl_renderer *ksdl_create_renderer(ksdl_window *win, const char *driver_name);
ksdl_renderer *ksdl_create_software_renderer(int32_t w, int32_t h);
void ksdl_destroy_renderer(ksdl_renderer *ren);
const char *ksdl_renderer_name(ksdl_renderer *ren);
bool ksdl_renderer_output_size(ksdl_renderer *ren, int32_t *w, int32_t *h);
bool ksdl_renderer_set_vsync(ksdl_renderer *ren, int32_t vsync);
bool ksdl_renderer_set_color(ksdl_renderer *ren, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
bool ksdl_renderer_set_blend(ksdl_renderer *ren, int32_t mode);
bool ksdl_renderer_clear(ksdl_renderer *ren);
bool ksdl_renderer_present(ksdl_renderer *ren);
bool ksdl_renderer_fill_rect(ksdl_renderer *ren, float x, float y, float w, float h);
bool ksdl_renderer_draw_rect(ksdl_renderer *ren, float x, float y, float w, float h);
bool ksdl_renderer_draw_line(ksdl_renderer *ren, float x1, float y1, float x2, float y2);
bool ksdl_renderer_draw_point(ksdl_renderer *ren, float x, float y);
bool ksdl_renderer_set_viewport(ksdl_renderer *ren, int32_t x, int32_t y, int32_t w, int32_t h);
bool ksdl_renderer_reset_viewport(ksdl_renderer *ren);
bool ksdl_renderer_set_clip(ksdl_renderer *ren, int32_t x, int32_t y, int32_t w, int32_t h);
bool ksdl_renderer_clear_clip(ksdl_renderer *ren);
ksdl_surface *ksdl_renderer_read(ksdl_renderer *ren);

/* Texture */
ksdl_texture *ksdl_create_texture(ksdl_renderer *ren, int32_t w, int32_t h);
void ksdl_destroy_texture(ksdl_texture *tex);
bool ksdl_texture_update_rgba(ksdl_texture *tex, const uint8_t *pixels, size_t len);
bool ksdl_texture_set_alpha(ksdl_texture *tex, uint8_t alpha);
bool ksdl_texture_set_color_mod(ksdl_texture *tex, uint8_t r, uint8_t g, uint8_t b);
bool ksdl_texture_draw(ksdl_renderer *ren, ksdl_texture *tex, float dx, float dy, float dw, float dh);
bool ksdl_texture_draw_ex(
    ksdl_renderer *ren,
    ksdl_texture *tex,
    float sx, float sy, float sw, float sh,
    float dx, float dy, float dw, float dh,
    double angle_deg,
    bool flip_h,
    bool flip_v
);

/* Surface (CPU RGBA32 pixel buffers + BMP I/O + blitting) */
ksdl_surface *ksdl_create_surface_rgba(int32_t w, int32_t h);
ksdl_surface *ksdl_surface_from_rgba(int32_t w, int32_t h, const uint8_t *pixels, size_t len);
ksdl_surface *ksdl_surface_load_bmp(const char *path);
void ksdl_destroy_surface(ksdl_surface *surf);
int32_t ksdl_surface_width(ksdl_surface *surf);
int32_t ksdl_surface_height(ksdl_surface *surf);
bool ksdl_surface_save_bmp(ksdl_surface *surf, const char *path);
bool ksdl_surface_fill_rect(ksdl_surface *surf, int32_t x, int32_t y, int32_t w, int32_t h, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
bool ksdl_surface_blit(ksdl_surface *src, ksdl_surface *dst, int32_t dx, int32_t dy);
/* Is there nothing between the rows? */
bool ksdl_surface_is_tight(ksdl_surface *surf);
const uint8_t *ksdl_surface_row(ksdl_surface *surf, int32_t y);

/* Events */
bool ksdl_poll_event(ksdl_event *out);
bool ksdl_wait_event_timeout(int32_t timeout_ms, ksdl_event *out);
bool ksdl_push_quit(void);
bool ksdl_push_user_event(int32_t code);

/* AudioStream (resampling / conversion / playback queue) */
ksdl_audio_stream *ksdl_create_audio_stream(int32_t src_rate, int32_t src_channels, int32_t dst_rate, int32_t dst_channels);
void ksdl_destroy_audio_stream(ksdl_audio_stream *stream);
bool ksdl_audio_put_f32(ksdl_audio_stream *stream, const float *samples, size_t count);
bool ksdl_audio_flush(ksdl_audio_stream *stream);
int32_t ksdl_audio_available_bytes(ksdl_audio_stream *stream);
int32_t ksdl_audio_get_f32(ksdl_audio_stream *stream, float *out_samples, size_t max_count);
bool ksdl_audio_clear(ksdl_audio_stream *stream);
bool ksdl_audio_set_gain(ksdl_audio_stream *stream, float gain);
float ksdl_audio_get_gain(ksdl_audio_stream *stream);

#endif
