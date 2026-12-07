# World at War offline multiplayer

> [!CAUTION]
> **Do not install or use this project until this notice is removed.** The steps below are for the planned fresh-install test on a second physical Xbox 360. Public installation is on hold.

The supported executable is **World at War multiplayer TU7** for Xbox 360, title ID `4156081C`, executable timestamp `4AD7C0EE`. The loader verifies the expected executable bytes before applying the patch. Compatibility with other executables and console kernel builds requires separate testing.

## What you need

- A physical Xbox 360 on retail kernel **17559**, already set up to run unsigned plugins through DashLaunch. The tested setup uses separate slots for the legacy CoD Xe plugin and botloader.
- Your own World at War game files and the supported TU7. Keep a separate, backed-up game directory for this install.
- Windows, Python 3.12, Visual Studio 2010 and a working Xbox 360 SDK build environment. The scripts use the standard SDK and MSBuild locations. Set `XDK` before building if your Xbox SDK is installed elsewhere.

## CoD Xe compatibility

The supported configuration is the older, standalone `codxe.xex` built from this fork's root solution, followed by the separate `botloader.xex` in another DashLaunch slot. This fork's legacy CoD Xe build deliberately skips WaW multiplayer. Botloader alone applies this project's WaW TU7 patch and verifies the original game bytes before writing any patch records. That check applies to the game image. Support for the console kernel and the installed plugin combination is a separate requirement.

The current upstream source reviewed at `e02f24c` uses a resident loader that starts a separate `modules/codxe.t4.mp.xex` as a title DLL for the same WaW TU7 executable. Its WaW module installs its own script and UI hooks, including hooks at entry points used by this patch. Running both against the same title is unsupported. The modular setup also caused Modern Warfare 2 TU6 to run out of physical memory during an earlier console test, and the tested configuration was restored to the legacy build. [Upstream loader](https://github.com/michaeloliverx/codxe/blob/e02f24c063ac7c07c085cb9d5ad01b639bb85cb4/src/bootstrap/main.cpp#L42) · [Upstream title list](https://github.com/michaeloliverx/codxe/blob/e02f24c063ac7c07c085cb9d5ad01b639bb85cb4/src/module/games.h#L28) · [Upstream WaW script hook](https://github.com/michaeloliverx/codxe/blob/e02f24c063ac7c07c085cb9d5ad01b639bb85cb4/src/game/t4/mp/components/gsc_loader.cpp#L26)

Botloader uses a fixed boot-time kernel hook location. The game-byte check runs later and cannot protect an unsupported kernel during boot. If you use the current upstream loader, a different kernel, or an unverified legacy build, stop before installing this package. On the supported setup, configure the two entries in your existing DashLaunch installation. A firmware or system flash update is outside this installation procedure.

## Build the local install

Keep the inputs and generated package on your computer. Put these inputs under `waw-offline/inputs/`.

| File | What to provide |
| --- | --- |
| `tu7_image.bin` | Flat, mapped, decrypted memory image of the TU7 `default_mp.xex`, based at `0x82000000`. Supply the image as a binary, starting at that base, with title update changes applied. A raw `.xex` or the disc revision will fail validation. |
| `ui_mp.ff` | Matching unmodified multiplayer menu fastfile. |
| `code_post_gfx_mp.ff` | Matching unmodified multiplayer post-graphics fastfile. |
| `common_mp.ff` | Stock multiplayer common fastfile containing `_callbacksetup.gsc`. The builder extracts and checks that one script before patching it. |

If your TU7 changes are supplied as a separate title-update patch, apply them to a working copy first. Tools such as [XexTool](https://github.com/Team-Resurgent/XexTool#usage) can dump the base image of a TU7 executable with `XexTool -b inputs\tu7_image.bin path\to\tu7\default_mp.xex`. Check the image before building with `Get-FileHash inputs\tu7_image.bin -Algorithm SHA256`. The expected hash is `9463e1e3b4f36e67044e3ec51c98ce2d64f67405f3167385384d194a9940d9e8`.

The exact input and output checks are in [build_package.py](build_package.py). The builder reconstructs the two patched menu fastfiles locally, builds the loader and native patch, and assembles a fresh install tree from an explicit list. It strips the native payload's link-time debug records, which can contain local build paths.

From `waw-offline` in PowerShell:

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe build_package.py inputs out\install
```

Use a new output directory for each build. `SHA256SUMS.txt` records the package files so you can check a transfer or compare builds. The stock inputs, SDK, rebuilt game fastfiles, and runtime profiles belong outside Git.

Build `codxe.sln` at this fork's root with `Release|Xbox 360` to obtain the legacy `build/Release/bin/codxe.xex`. The package builder creates `botloader.xex` and the WaW files separately. If the compatible legacy plugin is already on the console, use that existing copy.

## Install on Xbox 360

1. Close World at War to the dashboard. Back up the existing DashLaunch configuration, any existing botloader files, and the game files listed below. If you have a previous install, back up its whole `_codxe/mods/bot_warfare` directory including the local profiles.
2. Copy the contents of the generated `Hdd/` directory to the console HDD root. This puts `botloader.xex` at `Hdd:\botloader.xex` and the patch in `Hdd:\bots\`. Use your own trusted file transfer method. Let each transfer finish before starting another.
3. Copy the contents of generated `Game/` to the World at War directory that contains `default_mp.xex`. This installs the two menu fastfiles, the root `ui_xp.cfg` redirect, and the mod scripts. Keep the stock executable in place. For a prior install, preserve the existing `profiles` directory and generated progression files.
4. In your existing DashLaunch setup, point one slot to the compatible legacy `Hdd:\codxe.xex` and a later slot to `Hdd:\botloader.xex`. If you built the legacy plugin for a fresh setup, copy it to `Hdd:\codxe.xex` first. Back up the existing configuration before editing its plugin entries. Restart normally to load the plugins, then launch World at War multiplayer.
5. Open Multiplayer → System Link → Create Game. Use the **Bots** menu to choose Friends, Enemies, and difficulty. In a team match, Friends and Enemies are target team sizes, including humans already assigned to each side when the bots are added. Team fill runs once per match. After a match, verify rank and XP, return to the dashboard normally, and relaunch the title to check persistence.

The build creates an empty local profile directory. Each console generates its own data there. Sign into your own offline profile for a persistence test.

## Roll back

Quit the game to your dashboard. Restore your backed-up `ui_mp.ff`, `code_post_gfx_mp.ff`, the original root `ui_xp.cfg` if one was present, and any prior mod scripts. Keep a separate copy of your local profiles. Restore any prior patch file or remove the new one. Restore the previous DashLaunch plugin entries and any plugin binaries you replaced, then restart normally. A fresh WaW launch releases the title's in-memory patch.

## Test status

The project has seen bots load and play on physical hardware, Domination bots resume moving after captures, and offline XP save across matches. The package includes the newer CTF scoring-route change. CTF pickup has been observed, and scoring with this latest change still needs a match test. To reproduce it, start 1v1 CTF on Dome, leave the bot's own flag at home, and let it carry your flag back to its scoring zone. Confirm the score increments.

Bomb plant and defuse, full HQ and Sabotage play, live FFA Friends behavior, and DLC play still need validation. War objectives, mixed-human team-fill validation, and the intermittent Airfield bot stalls remain open. If a title opens but bots and menus are missing, verify the executable revision, check for a competing WaW multiplayer plugin, and verify that the `Hdd/` and `Game/` trees went to their separate destinations.
