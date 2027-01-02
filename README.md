# sdl

Full-featured SDL3 wrapper for Kraken — windows, HiDPI scaling, Metal surface handles, 2D hardware and software rendering, textures, CPU surfaces, typed events, keyboard/mouse/gamepad input, clipboard, displays, and real-time audio resampling streams.

## Add to a project

```sh
kraken add github.com/sturrdhq/kraken-sdl
```

It contains C code, which Kraken can't check, so `kraken add` asks first.

## Prerequisites

- **macOS (Homebrew):** `brew install sdl3`
- **Linux:** `sudo apt install libsdl3-dev` (or distro equivalent)

On a Mac, Kraken finds the Homebrew package by itself.

## Quick start

```kraken
import "sdl"
import { Color, Event, Rect } from "sdl"

fn main() fails str {
    let mut win = try sdl.window("Kraken SDL3", 800, 600)
    let mut ren = try win.renderer()

    let mut running = true
    while running {
        for ev in sdl.poll_events() {
            when ev {
                Quit | WindowCloseRequested(_) { running = false }
                _ {}
            }
        }
        ren.clear(Color.rgb(6u8, 34u8, 43u8))
        ren.fill_rect(Rect.new(100.0f32, 100.0f32, 200.0f32, 120.0f32), Color.rgb(255u8, 91u8, 58u8))
        ren.present()
        sdl.delay_ms(16u32)
    }
}
```

## Draw without a window

```kraken
import "sdl"
import { Color, Rect } from "sdl"

fn main() fails str {
    let mut ren = try sdl.software_renderer(160, 100)
    ren.clear(Color.rgb(6u8, 34u8, 43u8))
    ren.fill_rect(Rect.new(20.0f32, 20.0f32, 60.0f32, 60.0f32), Color.rgb(255u8, 91u8, 58u8))
    ren.fill_rect(Rect.new(90.0f32, 20.0f32, 50.0f32, 60.0f32), Color.rgb(255u8, 210u8, 63u8))
    ren.present()
    let px = try ren.read_rgba()
    print(
        f"kraken-sdl demo ok: SDL {sdl.version()} on {sdl.platform()} ({sdl.cpu_count()} cores, rendered {px.width}x{px.height})",
    )
}
```

## Run the tests

```sh
kraken test
```

## Good to know

- **Windows and events belong in `main`**, not in a task. In a task, making a window is an error.
- **Everything stays as long as it is used.** A texture keeps its renderer, and a renderer keeps its window. `quit` waits until they are all gone.
- **Sizes** go from 1 to 65,536. Others are errors.
- **The software renderer** draws only the visible part of a large texture. If even that is too much, because one pixel of the texture covers thousands on the screen, or because a turned texture is larger than about 8000 x 8000, you get an error.
- **Text and paths of dropped files** come whole. A file whose name isn't valid UTF-8 comes as `Event.Other`.

## License

MIT, see [LICENSE](LICENSE).
