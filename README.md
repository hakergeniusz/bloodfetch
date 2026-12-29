# bloodfetch

Fastfetch-parity system fetch written in Blood, derived from Ross Bratton's `bfetch` and aligned with fastfetch 2.73.1. It replaces subprocess probes with direct `/proc`, `/sys`, environment, `statvfs`/`statx`, CPUID, DRM and dconf/D-Bus reads (with a small C FFI shim for those kernel/system interfaces) so it remains faster than fastfetch and rustfetch while producing byte-for-byte matching output on the default structure.

## Parity

- fastfetch 2.73.1 default structure byte-for-byte: Title, Separator, OS, Host, Kernel, Uptime, Packages, Shell, Display, DE, WM, WMTheme, Theme, Icons, Font, Cursor, Terminal, CPU, GPU, Memory, Swap, Disk, LocalIp, Locale, Break, Colors
- JSON module schema matching fastfetch 2.73.1 (`--format json`)
- 544 built-in logos from fastfetch's MIT-licensed logo set (`--logo <name>`, `--list-logos`)
- Additional modules: BIOS, Board, Bootmgr, Btrfs, Chassis, CPUCache, CPUUsage, DateTime, DiskIO, NetIO, DNS, Editor, InitSystem, Loadavg, Camera, Custom, Gamepad, Keyboard, Logo, Media, Monitor, Mouse, NPU, PhysicalDisk, PhysicalMemory, Player, PowerProfile, Processes, TerminalSize, TerminalTheme, TPM, Users, Version, Wallpaper, Zpool
- CLI: `--help`, `--version`, `--version-raw`, `--print-structure`, `--list-modules`, `--list-features`, `--list-logos`, `--structure`/`-s`, `--logo`, `--logo-type`, `--pipe`, `--plain`, `--format json|default`, `--json`, `--color`, `--no-color`, `--key-value-separator`, `-c/--config`
- Config JSON modules with `type`, `key` and fastfetch `format` placeholders (e.g. OS/Kernel/Packages/CPU/GPU/Display/LocalIp/Bootmgr custom formats)
- No child processes spawned at runtime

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

`bench.sh` checks the fastfetch JSON schema and requires `bloodfetch` to beat fastfetch and rustfetch on the same host. On the development machine (Arch, i5-12400F), median wall time is ~5-6 ms versus ~9-10 ms for fastfetch and rustfetch across plain, JSON and default output.

## Layout

- `cli.blood`, `main.blood`, `config.blood` - CLI/config parsing and dispatch
- `modules.blood`, `render.blood`, `json.blood` - module text/JSON rendering
- `system.blood`, `desktop.blood`, `hardware.blood`, `extra.blood` - detection
- `logo.blood`, `logo_data.inc`, `help.blood`, `features.blood`, `modules_doc.blood`, `logos_doc.blood` - embedded assets/docs
- `gio_shim.c`, `cpu_tables.inc` - small C FFI shim for Linux/libc/DRM/CPUID/dconf/D-Bus/GIO fallback

## Credits

Derived from Ross Bratton's `bfetch` in `blood-utils`; built-in logos and x86 CPU identification tables follow fastfetch's MIT-licensed data. See [CREDITS.md](CREDITS.md). MIT licensed.
