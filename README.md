# bloodfetch

Fastfetch-parity system fetch written in Blood, derived from Ross Bratton's `bfetch` and aligned with fastfetch 2.73.1 and rustfetch on shared output. The default output path uses direct `/proc`, `/sys`, environment, `statvfs`/`statx`, CPUID, DRM and dconf/D-Bus reads (with a small C FFI shim) so it remains faster than fastfetch and rustfetch while producing byte-for-byte matching output on the default structure.

## Parity

- fastfetch 2.73.1 default structure byte-for-byte, including colors, logo palettes, percent thresholds and key alignment: Title, Separator, OS, Host, Kernel, Uptime, Packages, Shell, Display, DE, WM, WMTheme, Theme, Icons, Font, Cursor, Terminal, TerminalFont, CPU, GPU, Memory, Swap, Disk, LocalIp, Battery, PowerAdapter, Locale, Break, Colors
- rustfetch parity target (`RUSTFETCH_REF`, defaults to `rustfetch` on `PATH`): shared CLI output, logos, module list coverage, shared extra modules, default text, JSON and HyFetch features (when the reference supports them) are checked against rustfetch 0.2.x as well as fastfetch 2.73.1. Setting `BLOODFETCH_RUSTFETCH_PARITY=1` switches identity, linewrap default, module list, WM environment protocol, OS config format behavior and rustfetch-only options (`--local-only`, fake uptime, HyFetch) to byte-for-byte rustfetch 0.2.11 compatibility. Without it, standard bloodfetch keeps fastfetch 2.73.1 behavior. The copied rustfetch integration suite lives under `tests/rustfetch/` and passes in both modes
- HyFetch features from rustfetch: `--hyfetch-preset` (134 vendored presets, comma lists and `random`), `--hyfetch-mode` (`24bit`/`8bit` aliases), `--hyfetch-lightness`, `logo.hyfetch` config with `preset`/`mode`/`lightness`/`customPresets`, and per-line flag gradients for builtin, data and file logos
- JSON module schema matching fastfetch 2.73.1 (`--format json`)
- 544 built-in logos with fastfetch's colored art and palette overrides (`--logo`, `--logo-type small|spin|file|file-raw|data|data-raw|raw|command-raw|iterm|kitty-direct|kitty-icat|sixel|kitty|chafa`, `--logo-color-N`, `--logo-spin-speed-per-frame`/`-per-round`/`-tilt`/`-angle`, `--logo-position left|top|right|auto`, padding, width/height floors, `--chafa-*` options, image rendering via ImageMagick/Chafa and auto source detection)
- Modules: BIOS, Board, Bootmgr, Btrfs, Chassis, CPUCache, CPUUsage, DateTime, DiskIO, NetIO, DNS, Editor, InitSystem, Loadavg, Camera, Custom, Command, Gamepad, Keyboard, Logo, Media, Monitor, Mouse, NPU, PhysicalDisk, PhysicalMemory, Player, PowerProfile, Processes, TerminalSize, TerminalTheme, TPM, Users, Version, Wallpaper, Zpool, LM, Brightness, Sound, Wifi, Bluetooth, BluetoothRadio, OpenCL, OpenGL, Vulkan, Codec, PublicIp, Weather, Top
- CLI: informative output (`--help`, option-specific `--help <cmd>`, `--help-raw`, `--version`, `--version-raw`, `--print-structure`, `--list-modules`, `--list-features`, `--list-logos`, `--list-presets`, `--list-config-paths`, `--list-data-paths`, `--print-logos`, `--gen-config`), structure selection/disable, colors/brightness/key-width/padding/key-type/key-language, separators, percent/bar/size/freq/duration/fraction/temp formatting, logo options (including raw, command-raw, small, colors and placement), `--pipe`, `--format`, `--json`, `--show-errors`, `--stat`, `--watch`/`--dynamic-interval`, `--config`
- JSONC config loading (`config.jsonc`/`config.json5`), automatic config lookup gated on `NO_CONFIG`, `-c -` stdin configs, presets, module entries (`type`, `key`, `format`, `text`, command options, top/codec/brightness/publicip/weather/language/disk/localip/packages/display/cpu/dns/swap/title options), and `logo`/`general`/`display` root settings
- Optional probes use helper executables (`pactl`, `bluetoothctl`, `ddcutil`-free DDC/CI via I2C, `eglinfo`, `vulkaninfo`, `curl`) only when those modules are selected; the default output path spawns no child processes

## Install

```sh
./install.sh
```

Installs to `~/.local/bin/bloodfetch` by default. Use `--prefix DIR` or `--bin-dir DIR` to change the destination, `--no-build` to install an existing `./bloodfetch`, or `DESTDIR` for staged package installs. On pre-AVX2 x86-64 machines set `BLOOD_CPU=generic`.

One-liner (downloads the matching prebuilt GitHub release binary, verifies its SHA-256 sidecar, and falls back to building the source archive with the Blood compiler):

```sh
curl -fsSL https://hakergeniusz.github.io/bloodfetch/install.sh | sh
```

Prebuilt Linux `x86_64` and `aarch64` assets are built by `.github/workflows/release.yml` and attached to `v*` GitHub releases with `.sha256` sidecars. The piped installer accepts the same `--prefix`, `--bin-dir`, and `--version TAG` options via `sh -s -- ...`; set `BLOODFETCH_FROM_SOURCE=1` to force a source build.

## Build, test, benchmark

```sh
blood check .
blood lint .
blood test .
blood build bloodfetch.main -o bloodfetch --lto thin --opt 3
./bench.sh
```

For pre-AVX2 x86-64 machines build with `BLOOD_CPU=generic`:

```sh
BLOOD_CPU=generic blood build bloodfetch.main -o bloodfetch --lto thin --opt 3
```

`parity.sh` checks fastfetch 2.73.1 and rustfetch when available; override the references with `FASTFETCH_REF` and `RUSTFETCH_REF`. The rustfetch test suite is copied under `tests/rustfetch/`:

```sh
cargo test --manifest-path tests/rustfetch/Cargo.toml
BLOODFETCH_RUSTFETCH_PARITY=1 cargo test --manifest-path tests/rustfetch/Cargo.toml
```

Standard mode keeps bloodfetch defaults (fastfetch 2.73.1 behavior, with rustfetch-only features available where they do not conflict); the env var mode checks byte-for-byte rustfetch 0.2.11 output. Set `BLOODFETCH_BIN` to point the copied suite at a different binary.

`bench.sh` checks the fastfetch JSON schema and requires `bloodfetch` to beat fastfetch and rustfetch on the same host.

## Layout

- `src/cli.blood`, `src/main.blood`, `src/config.blood` - CLI/config parsing and dispatch
- `src/modules.blood`, `src/render.blood`, `src/json.blood`, `src/info.blood`, `src/format.blood`, `src/parse.blood` - module text/JSON rendering and formatting
- `src/system.blood`, `src/desktop.blood`, `src/hardware.blood`, `src/extra.blood`, `src/statfs.blood` - detection
- `src/logo.blood`, `src/spin.blood`, `src/icons.blood`, `src/help.blood`, `src/features.blood`, `src/modules_doc.blood`, `src/logos_doc.blood`, `src/widechar_width.inc` - logos, 3D spin and image rendering helpers, icons, docs, display width table
- `src/gio_shim.c`, `src/gio_ffi.blood`, `src/cpu_tables.inc` - C FFI shim for Linux/libc/DRM/CPUID/dconf/D-Bus/GIO/V4L2/I2C/nl80211/OpenCL/VA-API
- `src/*_data.inc` - embedded logo art/palettes, help text, translations and list data
- `tests/bloodfetch_tests.blood` - unit tests

## Credits

Derived from Ross Bratton's `bfetch` in `blood-utils`; built-in logos, module display translations and x86 CPU identification tables follow fastfetch's MIT-licensed data. See [CREDITS.md](CREDITS.md). MIT licensed.
