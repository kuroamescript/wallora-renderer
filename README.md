> **This is wallora-renderer**, a fork of [linux-wallpaperengine](https://github.com/Almamu/linux-wallpaperengine)
> used by [Wallora](https://github.com/kuroamescript/wallora). It follows upstream `main` and adds fixes that are
> not merged upstream yet. Every change is also offered upstream; once merged there, it disappears from this fork.
>
> **Changes compared to upstream**
> - Puppet characters (animated `.mdl` models of every version seen in the Workshop, MDLV0013–0023) are assembled
>   and animated, including several animation layers at once. Based on
>   [#625](https://github.com/Almamu/linux-wallpaperengine/pull/625) and the puppet culling part of
>   [#698](https://github.com/Almamu/linux-wallpaperengine/pull/698).
> - Image layers respect their opacity in `g_Color4` (fixes scenes that rendered completely black,
>   [#749](https://github.com/Almamu/linux-wallpaperengine/pull/749)).
> - Workshop shaders written for Wallpaper Engine's HLSL compiler build more often: mismatched vector sizes,
>   numeric conditions, non-constant global constants, unbalanced `#if`/`#endif` (the latter from
>   [#698](https://github.com/Almamu/linux-wallpaperengine/pull/698)).
> - Web wallpapers start: libcef is linked directly into the executable
>   ([#628](https://github.com/Almamu/linux-wallpaperengine/issues/628)), and Chromium no longer waits for the
>   desktop keyring.
> - Shaders that drivers reject because of implicit vector casts HLSL allows (e.g. NVIDIA C7011) are accepted.
> - Particles draw again with Wallpaper Engine's assets of December 2026: an `#include` inside an `#if` block only
>   counts when the block is active. Headers of features that are switched off (soft blending) were built in anyway
>   and broke the shader ([#763](https://github.com/Almamu/linux-wallpaperengine/pull/763)).
> - Workshop JSON files with trailing commas load, virtual files are rewound on every open, and text layer scripts
>   can use module imports (`import * as WEMath from 'WEMath'`).
> - Workshop presets (saved settings for another wallpaper, `"dependency"` in project.json) play: the host's project
>   runs with the preset's values ([#600](https://github.com/Almamu/linux-wallpaperengine/issues/600)).
> - Web wallpapers follow `--fps`, upload only the changed parts of the page and stop without aborting
>   (problems from [#680](https://github.com/Almamu/linux-wallpaperengine/issues/680)).
> - Timeline (keyframe) animations of values play: opening fades, pulses, slow zooms
>   ([#734](https://github.com/Almamu/linux-wallpaperengine/issues/734)). Object alpha, color and brightness reach
>   the shaders when they change while the scene runs (before, every pass kept the value from setup).
> - Particle turbulence (curl noise) uses analytic noise gradients: scenes with many particle systems need about
>   a third of the CPU time.
> - Hidden groups hide what is inside them (switchable variants, docks and media panels that are off by default).
> - The scene's point lights light layers that use them (genericimage2 with lighting); the slot and color packing
>   follows the description in [WallpaperMachine](https://github.com/MMFoundation/WallpaperMachine).
> - Light shafts (`"shape": "quad"` objects) are drawn: an untextured quad as tall as the canvas whose last effect
>   is added onto the scene, as described in [WallpaperMachine](https://github.com/MMFoundation/WallpaperMachine).
> - Property scripts run as their own layer: `thisLayer` is the script's layer in every frame, `init ()` runs once,
>   `scriptProperties` holds the script's own stored settings, and returned vectors keep all components.
>   `input.cursorWorldPosition` and `input.cursorLeftDown` report the real cursor instead of fixed values.
> - Property scripts really run: a module's `update`/`init` were never found (module evaluation returns a promise),
>   `createScriptProperties ()` returned nothing, and writes to `thisLayer` were dropped. A layer's own visibility,
>   scale and angles are no longer hidden behind its group values.
> - `Vec2`/`Vec3`/`Vec4` are script classes with the documented methods, the built-in modules `WEMath`, `WEColor`
>   (hue 0..1) and the missing `WEVector` are small script modules, and `engine` offers `canvasSize` and
>   `registerAudioBuffers`. Timers no longer free callbacks that are still in use.
> - A script error is logged once instead of every frame, and `console` can be replaced as in browsers.
> - `thisLayer.origin`, `.scale`, `.visible` and the other layer properties can be read and written (the object's
>   property handlers were never registered), while fields a script adds stay on the object.
> - `thisScene.createLayer`, `sortLayer` and `getLayerIndex` exist: audio visualizers build their bars, and assets of
>   scripts published as their own Workshop item are found under `workshop/<id>/`. `init ()` runs once the whole
>   scene is loaded; if it fails, what it changed on its layer is undone, so a half set up script can't hide it.
> - `thisLayer.getParent ()` returns the group or layer a layer sits in. Groups are script layers too: scripts move,
>   scale and hide them, and a group's own property scripts run.
> - `thisLayer.getVideoTexture ()` controls a layer's video: `play`, `pause`, `stop`, `isPlaying`,
>   `getCurrentTime`, `setCurrentTime`, `duration` and `rate` (intro clips, videos started by a click).
> - `thisLayer.getTextureAnimation ()` controls a sprite sheet or GIF: `play`, `pause`, `stop`, `join`,
>   `isPlaying`, `getFrame`, `setFrame`, `frameCount`, `duration` and `rate` (icons that switch frames, animations
>   with a pause in between). `thisLayer.getTransformMatrix ()` gives where a layer sits in the scene as a `Mat4`,
>   and layers tell their `name` and `size` (a text's size as drawn, which backgrounds behind song titles follow).
> - `thisLayer.getAnimation (name)` controls a property's timeline animation the same way, with its `fps` and
>   `name` (layers that start their loop at a random frame).
> - `thisScene.getCameraTransforms ()` and `setCameraTransforms ()` move a 2D scene's camera from a script (camera
>   swing); `zoom` is always 1.
> - `engine.setTimeout` and `engine.setInterval` work: the engine never registered itself, so every call failed
>   and stopped the script that made it.
> - Every script's `init ()` runs before the first `update ()` of any script, as in Wallpaper Engine, and scripts run
>   in the order the scene lists their layers instead of sorted by name: a script that reads what another one sets
>   up in its `init ()` failed. Media events run as their own layer's script, report their errors and carry
>   `textColor`.
> - `mediaThumbnailChanged` carries the album cover's colours (its most common one, two that differ from it, a
>   text colour readable on it, black or white) instead of fixed greys. `hasThumbnail` is true only for a cover the
>   renderer can read, a local `file://` image.
> - Covers in folders with spaces or letters like `ö` in their name are found: players write these as `%20` and
>   `%C3%B6` in the cover's address, which was taken literally, so the cover stayed empty.
> - `mediaTimelineChanged` gives `position` and `duration` in seconds; they were microseconds, so a script showing
>   the time played showed hours of nonsense.
> - Media events go out only when their part changed: every position update (every two seconds while a song
>   plays) sent all four, so a song title that slides in on `mediaPropertiesChanged` started over and over. A script
>   hears the whole media state once, after its `init ()`.
> - Several scenes in one renderer (several screens, a playlist) keep their script objects apart: video and sprite
>   animation objects kept the class numbers of the first scene, which the next scene handed out again to its layers
>   and its `engine` object, so layers and videos lost their properties and methods, and closing the scene crashed.
> - Scripts get a 2D scene's camera from the canvas' lower left corner in every scene, also where the editor left the
>   camera away from `0 0 0`: there the camera swing shifted the whole scene, and handing back what
>   `getCameraTransforms ()` gave moved it by twice the camera's height.
> - What a script gives where a vector belongs but is none (an array, `{}`) is ignored instead of throwing a C++
>   exception through the script engine: a property script returning one ended the wallpaper, and
>   `setCameraTransforms ()` with one left the script engine broken.
> - A timeline a script takes over with `getAnimation ()` goes on from where it is instead of jumping to the time
>   since the renderer started, also when the script takes it over before the scene's first frame; a timeline with a
>   broken length no longer asks for more memory than there is.
> - `setTimeout` and `setInterval` callbacks run as the script that set them: `thisLayer` was whichever layer's
>   script ran last.
> - A script that calls `thisScene.createLayer ()` for a layer with scripts of its own goes on as itself:
>   `thisLayer` was the new layer from then on.
> - A sound file that breaks off while playing ends there: the sound counted as playing forever, and its layer never
>   went on to the next file.
> - A repeating sound that has nothing to play, or whose file cannot seek back (`.m4a`), ends instead of reading its
>   end over and over on a whole CPU core.
> - Seeking outside a file read from a package fails as it does in a file: a broken sound or model that asked for a
>   place past the end made the next read copy a negative size and crash.
> - The media player is asked for its position every two seconds as intended: it was asked on every frame, with a
>   call that blocks up to 25 seconds when the player hangs. When the player quits, the renderer stops asking instead
>   of logging an error and losing memory on every frame.
> - A player that starts playing after the renderer did is asked for its song: players that only announce that they
>   play (Chromium, mpv) left title, artist, cover and length empty until the next song.
> - `thisObject` works in property scripts, and `getAnimation ()` without a name controls the timeline of the
>   property the script belongs to (play and pause icons that flash when a song starts or stops). A timeline that
>   plays once starts over when played after its end, and one marked `startpaused` on a layer waits for a script.
> - An album cover that exists but cannot be opened (the browser deletes it while it is read, or it has no read
>   rights) no longer ends the renderer: opening it failed with an error the media code did not catch.
> - With no player playing, a paused one is taken, as in Wallpaper Engine: its cover shows and scripts hear that it is
>   paused. A player that does not answer no longer hides the others.
> - Scripts get `applyUserProperties` once after their `init`, with the values of all user properties, as in
>   Wallpaper Engine. Wallpapers that start the song picked in their settings this way (music pickers) play it now.
> - Sound layers are script layers: `play`, `stop` and `isPlaying` (music pickers, voices on click). Sounds marked
>   `startsilent` wait for a script instead of all playing at once, and a sound played to its end can be played
>   again.
> - Audio fixes: mono files no longer overflow the resampling buffer, streams no longer share one decoder
>   position, the last packet of a sound is played, and the audio thread never waits for a file to be read.
>   Removing a sound waits until the mixer is done with it and frees its buffers.
> - Sound layers play their files one at a time: `loop` one after another over and over, `random` another one after
>   a pause of `mintime` to `maxtime` seconds, `single` once in order (before, all files of a layer played at the
>   same time, and `random` played only once). A layer's volume is applied, also when a setting such as a music
>   volume slider controls it (it was ignored).
> - A freed sound closes its file and frees its reader: every sound left an open file or memory behind.
> - Native script functions no longer take `this` on trust: calling one with another object as `this` corrupted
>   memory.
> - On Wayland the wallpaper registers its layer as `desktop`, so KDE's "Show Desktop" and "Peek at Desktop" keep
>   it visible instead of hiding it like a window. Layer rules in niri or Hyprland must match `desktop` instead of
>   `linux-wallpaperengine`.
> - Colours written as whole numbers up to 1 (`"1 1 1"`, as Wallpaper Engine stores white) are read as fractions
>   instead of 0-255, so they no longer turn nearly black; `#rrggbb` and `#rrggbbaa` colours parse correctly.
> - Text with spaces in it stays text: a text layer's words ("Artist: …") and a script setting that names a layer
>   ("Media Left") were read as a vector, so the layer showed nothing and the script got a vector instead of a name.
> - `WALLORA_SCREENSHOT_SECONDS` waits real time before a screenshot, so fade-ins and web pages are captured.
> - `tools/wallora-compat/compat.py` renders every subscribed Workshop wallpaper and reports which kinds of
>   problems affect how many of them.
>
> The branch `wallora` holds the fork, `main` mirrors upstream. The rest of this README is upstream's.
> License: GPL-3.0, like upstream.

<p align="center">
	<a href="https://github.com/Almamu/linux-wallpaperengine/blob/main/LICENSE"><img src="https://img.shields.io/github/license/Almamu/linux-wallpaperengine" /></a>
    <a href="https://github.com/Almamu/linux-wallpaperengine/actions?query=branch%3Amain"><img src="https://img.shields.io/github/actions/workflow/status/Almamu/linux-wallpaperengine/cmake.yml?branch=main" /></a>
    <img src="https://img.shields.io/coderabbit/prs/github/Almamu/linux-wallpaperengine?utm_source=oss&utm_medium=github&utm_campaign=Almamu%2Flinux-wallpaperengine&labelColor=171717&color=FF570A&link=https%3A%2F%2Fcoderabbit.ai&label=CodeRabbit+Reviews" />
    <a href="https://github.com/Almamu/linux-wallpaperengine/pulse"><img src="https://img.shields.io/endpoint?url=https://ghloc.vercel.app/api/Almamu/linux-wallpaperengine/badge?filter=.cpp$,.h$&style=flat&logoColor=white&label=Lines of Code" /></a>
	<a href="https://www.codefactor.io/repository/github/almamu/linux-wallpaperengine"><img src="https://img.shields.io/codefactor/grade/github/Almamu/linux-wallpaperengine" /></a>
	<a href="https://github.com/Almamu/linux-wallpaperengine/graphs/commit-activity"><img src="https://img.shields.io/github/commit-activity/m/Almamu/linux-wallpaperengine" /></a>
	<a href="https://github.com/Almamu/linux-wallpaperengine/graphs/contributors"><img src="https://img.shields.io/github/contributors/Almamu/linux-wallpaperengine" /></a>
	<a href="https://github.com/Almamu/linux-wallpaperengine/issues"><img src="https://img.shields.io/github/issues-raw/Almamu/linux-wallpaperengine" /></a>
	<a href="https://github.com/Almamu/linux-wallpaperengine/issues?q=is%3Aissue+is%3Aopen+label%3A%22help%20wanted%22"><img src="https://img.shields.io/github/issues/Almamu/linux-wallpaperengine/help%20wanted?color=green" alt="help wanted"></a>
    <a href="https://wpengine.alma.mu/"><img src="https://img.shields.io/badge/showcase_gallery-blue" alt="Showcase gallery" /></a>
    <a href="https://deepwiki.com/Almamu/linux-wallpaperengine"><img src="https://img.shields.io/badge/Deepwiki-Almamu%2Flinux--wallpaperengine-blue?logo=data%3Aimage%2Fpng%3Bbase64%2CiVBORw0KGgoAAAANSUhEUgAAACwAAAAyCAYAAAAnWDnqAAAAAXNSR0IArs4c6QAAA05JREFUaEPtmUtyEzEQhtWTQyQLHNak2AB7ZnyXZMEjXMGeK%2FAIi%2BQuHrMnbChYY7MIh8g01fJoopFb0uhhEqqcbWTp06%2Fuv1saEDv4O3n3dV60RfP947Mm9%2FSQc0ICFQgzfc4CYZoTPAswgSJCCUJUnAAoRHOAUOcATwbmVLWdGoH%2F%2FPB8mnKqScAhsD0kYP3j%2FYt5LPQe2KvcXmGvRHcDnpxfL2zOYJ1mFwrryWTz0advv1Ut4CJgf5uhDuDj5eUcAUoahrdY%2F56ebRWeraTjMt%2F00Sh3UDtjgHtQNHwcRGOC98BJEAEymycmYcWwOprTgcB6VZ5JK5TAJ%2BfXGLBm3FDAmn6oPPjR4rKCAoJCal2eAiQp2x0vxTPB3ALO2CRkwmDy5WohzBDwSEFKRwPbknEggCPB%2FimwrycgxX2NzoMCHhPkDwqYMr9tRcP5qNrMZHkVnOjRMWwLCcr8ohBVb1OMjxLwGCvjTikrsBOiA6fNyCrm8V1rP93iVPpwaE%2BgO0SsWmPiXB%2Bjikdf6SizrT5qKasx5j8ABbHpFTx%2BvFXp9EnYQmLx02h1QTTrl6eDqxLnGjporxl3NL3agEvXdT0WmEost648sQOYAeJS9Q7bfUVoMGnjo4AZdUMQku50McDcMWcBPvr0SzbTAFDfvJqwLzgxwATnCgnp4wDl6Aa%2BAx283gghmj%2Bvj7feE2KBBRMW3FzOpLOADl0Isb5587h%2FU4gGvkt5v60Z1VLG8BhYjbzRwyQZemwAd6cCR5%2FXFWLYZRIMpX39AR0tjaGGiGzLVyhse5C9RKC6ai42ppWPKiBagOvaYk8lO7DajerabOZP46Lby5wKjw1HCRx7p9sVMOWGzb%2FvA1hwiWc6jm3MvQDTogQkiqIhJV0nBQBTU%2B3okKCFDy9WwferkHjtxib7t3xIUQtHxnIwtx4mpg26%2FHfwVNVDb4oI9RHmx5WGelRVlrtiw43zboCLaxv46AZeB3IlTkwouebTr1y2NjSpHz68WNFjHvupy3q8TFn3Hos2IAk4Ju5dCo8B3wP7VPr%2FFGaKiG%2BT%2Bv%2BTQqIrOqMTL1VdWV1DdmcbO8KXBz6esmYWYKPwDL5b5FA1a0hwapHiom0r%2FcKaoqr%2B27%2FXcrS5UwSMbQAAAABJRU5ErkJggg%3D%3D" alt="DeepWiki documentation" /></a>
</p>

# 🖼️ Linux Wallpaper Engine

Bring **Wallpaper Engine**-style live wallpapers to Linux! This project allows you to run animated wallpapers from Steam’s Wallpaper Engine right on your desktop.

> ⚠️ This is an educational project that evolved into a functional OpenGL-based wallpaper engine for Linux. Expect some limitations and quirks!

---

## 📦 System Requirements

To compile and run this, you'll need:

- OpenGL 3.3 support
- CMake
- LZ4, Zlib
- SDL2
- FFmpeg
- X11 or Wayland
- Xrandr (for X11)
- GLFW3, GLEW, GLUT, GLM
- MPV
- PulseAudio
- FFTW3

Install the required dependencies on Ubuntu/Debian-based systems:

### Ubuntu 22.04
```bash
sudo apt-get update
sudo apt-get install build-essential cmake libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libglew-dev freeglut3-dev libsdl2-dev liblz4-dev libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libxxf86vm-dev libglm-dev libglfw3-dev libmpv-dev mpv libmpv1 libpulse-dev libpulse0 libfftw3-dev libfreetype-dev
```

### Ubuntu 24.04
```bash
sudo apt-get update
sudo apt-get install build-essential cmake libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libgl-dev libglew-dev freeglut3-dev libsdl2-dev liblz4-dev libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libxxf86vm-dev libglm-dev libglfw3-dev libmpv-dev mpv libmpv2 libpulse-dev libpulse0 libfftw3-dev libfreetype-dev
```

### Alt linux
```bash
sudo epm update
sudo epm install gcc-c++ make cmake libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel libGL-devel libGLEW-devel freeglut-devel libSDL2-devel liblz4-devel libavcodec-devel libavformat-devel libavutil-devel libswscale-devel libXxf86vm-devel libglm-devel libglfw3-devel libmpv-devel mpv libpulseaudio-devel libpulseaudio libfftw3-devel libpng-devel libffi-devel libswresample-devel libgmpxx-devel
```

Install the required dependencies on RHEL/Fedora-based systems:

### Fedora 42
```bash
sudo dnf update
sudo dnf install gcc g++ cmake libXrandr-devel libXinerama-devel libXcursor-devel libXi-devel mesa-libGL-devel glew-devel freeglut-devel SDL2-devel lz4-devel ffmpeg ffmpeg-free-devel libXxf86vm-devel glm-devel glfw-devel mpv mpv-devel pulseaudio-libs-devel fftw-devel gmp-devel
```

---

## 🐧 Arch Linux Users

You can install this directly from the AUR using your favorite AUR helper:

```bash
yay -S linux-wallpaperengine-git
```

> This installs the latest development version.

**Note:** You’ll still need assets from the official Wallpaper Engine (via Steam). See below for details.

---

## 🚀 Getting Started

### 1. Get Wallpaper Engine Assets

You **must own and install Wallpaper Engine** via Steam. This provides the required assets used by many backgrounds.

Right now the application will automatically detect everything for you as long as the official Wallpaper Engine is installed
in one of these locations:

```
~/.steam/steam/steamapps/common
~/.local/share/Steam/steamapps/common
~/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/common
~/snap/steam/common/.local/share/Steam/steamapps/common
```

> ✅ If Wallpaper Engine is installed in one of these paths, the assets will be detected automatically!

---

#### ❗ If Assets Aren’t Found Automatically

If the assets are not detected automatically, you'll see a message like this:
```
Cannot find a valid assets folder, resolved to 'assets'
```

You can copy the `assets` folder manually:

1. In Steam, right-click **Wallpaper Engine** → **Manage** → **Browse local files**
2. Copy the `assets` folder
3. Paste it into the same folder where the `linux-wallpaperengine` binary is located (build/output if you followed the build instructions)

Another option is to specify the path manually with the `--assets-dir` option, like this:
```bash
linux-wallpaperengine --assets-dir /path/to/assets
```
---

### 2. Build from Source

> ⚠️ If you installed the AUR package mentioned before, you can skip this step.

Clone the repo:

```bash
git clone --recurse-submodules https://github.com/Almamu/linux-wallpaperengine.git
cd linux-wallpaperengine
```

Build it:

```bash
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE='Release' ..
make
```

Once the build process is finished, this should create a new `output` folder containing the app and all the required
support files to run.

---

## 🧪 Usage

Basic syntax:

```bash
linux-wallpaperengine [options] <background_id or path>
```

You can use either:
- A Steam Workshop ID (e.g. `1845706469`)
- A path to a background folder

---

### What about a GUI?

Implementing a GUI is out of scope for now.
There's a few developers that decided to focus on this and created their own.
If you're one of those developers, feel free to open an issue to get your project included here!

- [simple-linux-wallpaperengine-gui](https://github.com/Maxnights/simple-linux-wallpaperengine-gui) by @Maxnights
- [linux-wallpaper-engine](https://github.com/jagrat7/linux-wallpaper-engine) by @jagrat7
- [wallpaperengine-gui](https://github.com/MikiDevLog/wallpaperengine-gui) by @MikiDevLog
- [linux-wallpaperengine-controllfer for Noctalia Shell](https://noctalia.dev/plugins/linux-wallpaperengine-controller/) by @PaloMiku
- [waypaper](https://github.com/anufrievroman/waypaper) by @anufrievroman

### 🔧 Common Options

| Option | Description |
|--------|-------------|
| `--silent` | Mute background audio |
| `--volume <val>` | Set audio volume |
| `--noautomute` | Don't mute when other apps play audio |
| `--no-audio-processing` | Disable audio reactive features |
| `--fps <val>` | Limit frame rate |
| `--hwdec <mode>` | Set libmpv hardware decoding: `auto`, `nvdec-copy`, or `no` (default: `auto`) |
| `--window <XxYxWxH>` | Run in windowed mode with custom size/position |
| `--screen-root <screen>` | Set as background for specific screen |
| `--screen-span <screen-1>,<screen-2>,...` | Stretch a single wallpaper across multiple screens |
| `--bg <id/path>` | Assign a background to a specific screen (use after `--screen-root`/`--screen-span`) |
| `--scaling <mode>` | Wallpaper scaling: `stretch`, `fit`, `fill`, or `default` |
| `--clamping <mode>` | Set texture clamping: `clamp`, `border`, `repeat` |
| `--assets-dir <path>` | Set custom path for assets |
| `--screenshot <file>` | Save screenshot (PNG, JPEG, BMP) |
| `--list-properties` | Show customizable properties of a wallpaper |
| `--set-property name=value` | Override a specific property |
| `--disable-mouse` | Disable mouse interaction |
| `--disable-parallax` | Disable parallax effect on backgrounds that support it |
| `--no-fullscreen-pause` | Prevent pausing while fullscreen apps are running |
| `--fullscreen-pause-only-active` | Wayland only: pause only when a fullscreen window is active |
| `--fullscreen-pause-ignore-appid <val>` | Wayland only: ignore fullscreen windows whose app_id contains `<val>` (repeatable) |

---

### 💡 Examples

#### Run a background by ID
```bash
linux-wallpaperengine 1845706469
```

#### Run a background from a folder
```bash
linux-wallpaperengine ~/backgrounds/1845706469/
```

#### Assign backgrounds to screens with scaling
```bash
linux-wallpaperengine \
  --scaling stretch --screen-root eDP-1 --bg 2667198601 \
  --scaling fill --screen-root HDMI-1 --bg 2667198602
```

#### Stretch one wallpaper across multiple monitors
```bash
linux-wallpaperengine \
  --scaling fill --screen-span HDMI-A-1,DP-2,DP-3 --bg 1845706469
```

#### Run in a window
```bash
linux-wallpaperengine --window 0x0x1280x720 1845706469
```

#### Limit FPS to save power
```bash
linux-wallpaperengine --fps 30 1845706469
```

#### Take a screenshot
```bash
linux-wallpaperengine --screenshot ~/wallpaper.png 1845706469
```

This can be useful as output for pywal or other color systems that use images as basis to generate a set of colors
to apply to your system.

#### View and change properties
```bash
linux-wallpaperengine --list-properties 2370927443
```

The output includes all the relevant information for each of the different properties:
```
barcount - slider
	Description: Bar Count
	Value: 64
	Minimum value: 16
	Maximum value: 64
	Step: 1

bloom - boolean
	Description: Bloom
	Value: 0
frequency - combolist
	Description: Frequency
	Value: 2
		Posible values:
		16 -> 1
		32 -> 2
		64 -> 3

owl - boolean
	Description: Owl
	Value: 0
rain - boolean
	Description: Rain
	Value: 1
schemecolor - color
	Description: ui_browse_properties_scheme_color
	R: 0.14902 G: 0.23137 B: 0.4 A: 1
visualizer - boolean
	Description: <hr>Add Visualizer<hr>
	Value: 1
visualizercolor - color
	Description: Bar Color
	R: 0.12549 G: 0.215686 B: 0.352941 A: 1
visualizeropacity - slider
	Description: Bar Opacity
	Value: 1
	Minimum value: 0
	Maximum value: 1
	Step: 0.1

visualizerwidth - slider
	Description: Bar Spacing
	Value: 0.25
	Minimum value: 0
	Maximum value: 0.5
	Step: 0.01
```

Any of these values can be modified with the --set-property switch. Say you want to enable the bloom in this background, you would do so like this:
```
linux-wallpaperengine --set-property bloom=1 2370927443
```

---

## 🧪 Wayland & X11 Support

- **Wayland**: Works with compositors that support `wlr-layer-shell-unstable`. Uses `xdg-output-unstable-v1` for accurate monitor positioning (required for `--screen-span`).
- **X11**: Requires XRandr. Use `--screen-root <screen_name>` (as shown in `xrandr`).

> ⚠ For X11 users: Currently doesn't work if a compositor or desktop environment (e.g. GNOME, KDE, Nautilus) is drawing the background.

---

## 🌈 Example Backgrounds

![example1](docs/images/example.gif)
![example2](docs/images/example2.gif)

Want to see more examples of backgrounds that work? Head over to the [project's website](https://wpengine.alma.mu/#showcase)

## 🪲 Common issues
### Black screen when setting as screen's background
This can be caused by a few different things depending on your environment and setup.

### X11
Common symptom of a compositor drawing to the background which prevents Wallpaper Engine from being properly visible.
The only solution currently is disabling the compositor so Wallpaper Engine can properly draw on the screen

### NVIDIA
Some users have had issues with GLFW initialization and other OpenGL errors. These are generally something that's
worth reporting in the issues. Sometimes adding this variable when running Wallpaper Engine helps and/or solves
the issue:
```bash
__GL_THREADED_OPTIMIZATIONS=0 linux-wallpaperengine
```

We'll be looking at improving this in the future, but for now it can be a useful workaround.

---

## 🙏 Special Thanks

- [RePKG](https://github.com/notscuffed/repkg) – for texture flag insights
- [RenderDoc](https://github.com/baldurk/renderdoc) – the best OpenGL debugger out there!
