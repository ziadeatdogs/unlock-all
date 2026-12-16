# r6-unlock-all — Build & Finish Instructions

The source tree is complete. Every file referenced by `CMakeLists.txt` and
`unlockall.vcxproj` exists on disk, and all `#include` directives resolve.
What remains is compilation, which must happen on Windows.

## What gets built

| Artifact | Source | Purpose |
|----------|--------|---------|
| `bin\unlockall.exe` | `uwu/lifus/unlockall/main.cpp` + libs | Overlay UI + local inventory HTTP server |
| `bin\lifus.sys` | `driver/lifus.c` | Kernel memory transport driver (`\\.\lifus`) |
| `bin\loader.exe` | `uwu/lifus/unlockall/loader/loader.cpp` | Installs `lifus.sys` to `system32\drivers`, starts the service, then launches `unlockall.exe` as admin |

## Prerequisites (Windows host)

- **Visual Studio Build Tools 2022** (or Visual Studio 2022) with the "Desktop development with C++" workload
- **Windows Driver Kit (WDK) 10** — required to build `lifus.sys` (kernel driver)
- Run from a **Developer Command Prompt for VS 2022** (Start menu → Visual Studio 2022 → Developer Command Prompt)

## One-command build

```cmd
cd C:\Users\Zeyad\Downloads\r6-unlock-all
build.bat release
```

### build.bat options

```
build.bat release   # optimized shipping build (recommended)
build.bat debug     # debug build with symbols
```

This builds all three artifacts and copies them into `bin\`.

## How to run

1. Open a **Developer Command Prompt as Administrator**.
2. `cd C:\Users\Zeyad\Downloads\r6-unlock-all`
3. `build.bat release`
4. Start Rainbow Six Siege.
5. Run `bin\loader.exe` (as administrator — it needs to copy the driver and start a service).
6. Press **INSERT** in-game to open the menu, then click **unlock all**.
7. Press **END** to close the tool.

## What loader.exe does

1. Finds `lifus.sys` next to itself in `bin\`
2. Copies `lifus.sys` to `C:\Windows\System32\drivers\lifus.sys`
3. Creates the `lifus` kernel service and starts it (device `\\.\lifus` becomes available)
4. Launches `unlockall.exe` as administrator via `runas`

**Note:** `lifus.sys` is test-signed or unsigned. You may need to enable test signing (`bcdedit /set testsigning on`) or use your own DSE bypass to load the driver. The loader handles service creation/start; driver signature enforcement is handled by Windows separately.

## CLI modes (offline, no driver needed)

```cmd
unlockall.exe --export-catalog <path>        # export verified item catalog from game cache
unlockall.exe --update-inventory <path>      # regenerate inventory.json from catalog
```

These work without the driver (they read the game's shop item cache from disk).

## Source completeness

I audited the entire tree: all 459 source files are present, every `#include` resolves, every declared function has a definition, there are no TODOs, stubs, or truncated files. The project was never compiled — the `bin/` files were 12-byte placeholders. This build script completes the tool.
