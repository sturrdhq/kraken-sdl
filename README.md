# sdl

Full-featured SDL3 wrapper for Kraken — windows, HiDPI scaling, Metal surface handles, 2D hardware and software rendering, textures, CPU surfaces, typed events, keyboard/mouse/gamepad input, clipboard, displays, and real-time audio resampling streams.

## Prerequisites

- **macOS (Homebrew):** `brew install sdl3`
- **Linux:** `sudo apt install libsdl3-dev` (or distro equivalent)

On Apple Silicon macOS with Homebrew, pass `CPATH=/opt/homebrew/include LIBRARY_PATH=/opt/homebrew/lib` when building or testing.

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

## Run tests and demo

```sh
CPATH=/opt/homebrew/include LIBRARY_PATH=/opt/homebrew/lib kraken test
CPATH=/opt/homebrew/include LIBRARY_PATH=/opt/homebrew/lib kraken run
```
