# Demolition Racer for Nintendo Switch

This is an unofficial homebrew port of the US PlayStation game for the first-generation Nintendo Switch OLED. It aims to keep the original menus, loading screens, and racing intact.

**The game is not included.** This repository contains reconstructed port code, not the original game's source code, disc image, or retail game assets. You must supply your own disc dump. The port runs on the Switch without a PlayStation emulator or BIOS.

**New in v0.2.6:** Optional hardware anisotropic filtering for validated opaque track surfaces, plus visible-startup shader preparation to avoid the measured cold first-race setup stall. Existing `ANISOTROPIC_FILTER: x16` requests are honored when eligible; OFF/absent keeps the previous path. Update by replacing only the NRO. See [release notes and exact binary identity](docs/releases/v0.2.6.md); the accepted binary is unchanged and still identifies itself internally as 0.2.5.

## 1. Make the `DATA` folder

If you don't already have the project files, open the [latest release page](https://github.com/techroy23/DemolitionRacer-NX/releases/latest), download **Source code (zip)** under **Assets**, and extract it. The ZIP includes the Python script and `settings.yaml`. You don't need to build anything.

Install [Python 3.11 or newer](https://www.python.org/downloads/). You don't need any extra Python packages or Switch build tools for this step.

In the folder that contains this README, create a `DISC` folder and put both files from your own unmodified US disc dump (`SLUS-00969`) inside it:

```text
DISC/
  Demolition Racer (USA).bin
  Demolition Racer (USA).cue
```

Open PowerShell or a terminal in the folder that contains this README, not inside `DISC`, and run:

```sh
python tools/prepare_assets.py
```

The script makes `dist/switch/DemolitionRacer/DATA/`. It won't change your disc files or overwrite an existing `DATA` folder. If it says the disc is unsupported, check that you have the unmodified US release; renaming a different release won't make it work.

## 2. Download the Switch app

[Download `DemolitionRacer.nro`](https://github.com/techroy23/DemolitionRacer-NX/releases/latest/download/DemolitionRacer.nro). This is the file you open on your Switch. It won't run without the `DATA` folder you made in step 1 from your own disc dump.

Prefer to compile the app yourself? See the [build guide](technical.md#build-the-switch-app).

## 3. Copy it to your Switch

Your Switch must already be able to open the Homebrew Menu.

1. Put `DemolitionRacer.nro` and a copy of [settings.yaml](switch/settings.yaml) beside the generated `DATA` folder in `dist/switch/DemolitionRacer/`. Keep your existing settings if you're updating.
2. Copy `dist/switch/DemolitionRacer/` into `switch/` on your SD card. The app should land at `switch/DemolitionRacer/DemolitionRacer.nro`, with `DATA/` right beside it.
3. Open **Demolition Racer** from the Homebrew Menu. To quit, hold **+**, **−**, **ZL**, and **ZR** together.

If something breaks, share the dated `.log` file next to the NRO and say what was on screen when it happened. Keep your disc dump and generated `DATA` files private.

## Settings (`settings.yaml`)

Copy the [settings template](switch/settings.yaml) from the source ZIP, or download the [raw file](https://raw.githubusercontent.com/techroy23/DemolitionRacer-NX/main/switch/settings.yaml). Save it as `switch/DemolitionRacer/settings.yaml` on the SD card, beside `DemolitionRacer.nro`. Edit it in a text editor, then close and relaunch the game. The file is optional; the app uses built-in defaults if it is missing.

| Setting | What it does |
| --- | --- |
| `UPSCALE` | `FIT` (default), `x2`, `x3`, or `x4`. Set `UPSCALE: x4` for a centered 1280×960 game image on a supported 1080p docked display. The 720p path caps it at `x3`. |
| `DISPLAY_FILTER` | `NEAREST` (default) keeps sharp pixels. `BILINEAR` softens the race image and HUD only. |
| `DISPLAY_WORKER` | `false` (default) or `true`. Can split software bilinear scaling across two cores; GPU scaling does not use it. |
| `CAR_LOD` | `STOCK` (default) or `EXTENDED` to keep the original near-car model visible a little farther away. |
| `TRACK_DISTANCE` | `STOCK` (default) or `EXTENDED` to draw more of the already-loaded track where supported. |
| `FPS_OVERLAY` | `false` (default) or `true`. Shows display submissions per second, not unique game frames. |
| `ANISOTROPIC_FILTER` | OFF/absent keeps the previous path. `x16` requests driver-clamped hardware AF on validated opaque track surfaces; `x1` is a base-linear comparison control. Unsafe surfaces fall back. |
| `LOG` | `false` disables log files. Otherwise choose `FATAL`, `ERROR`, `WARN`, `INFO`, `DEBUG`, or `TRACE`, from least to most detail. The template uses `DEBUG`; the built-in default is `INFO`. |

All four car-detail/scenery-distance combinations retain the eligible solo GPU path and track perspective correction. `NEAREST`, `BILINEAR`, scaling and display worker do not gate it. Cars and unverified track packets remain affine; this does not promise correction on every polygon. The compatibility test build still needs Switch hardware comparison across the four combinations; see the [test matrix and producer audit](switch/extended-geometry-test.md). MSAA and tessellation remain unsupported and ignored. Track AF is presentation-only and conservatively gated; it does not filter cars/HUD or promise AF on every surface. Hardware AF16-versus-AF1 optical improvement and atlas-border quality are not universally established.

When updating, replace only the NRO and keep your existing `settings.yaml`, `DATA/`, and `SAVE/`. Missing settings use their defaults, so you can add new options without replacing the file.

## More information

The Switch Homebrew Menu icon and launcher splash artwork were sourced from [Demolition Racer on SteamGridDB](https://www.steamgriddb.com/game/5270215). These are separate from the original in-game loading screen, which comes from your disc dump.

- [Project goals, status, and credits](project.md)
- [Build, settings, and technical notes](technical.md)
- [Install instructions for AI assistants](AI.md)
- [Porting plan and parity checks](PLAN.MD)
