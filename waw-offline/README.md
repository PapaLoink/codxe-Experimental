# World at War offline multiplayer

The supported executable is **World at War multiplayer TU7** for Xbox 360, title ID `4156081C`, executable timestamp `4AD7C0EE`. The loader verifies the expected executable bytes before applying the patch. Compatibility with other executables and console kernel builds requires separate testing.

## What you need

- A physical Xbox 360 already set up to run unsigned plugins, with a working dashboard and an available DashLaunch plugin slot.
- Your own World at War game files and the supported TU7. Keep a separate, backed-up game directory for this install.
- Windows, Python 3.12, Visual Studio 2010 and a working Xbox 360 SDK build environment. The scripts use the standard SDK and MSBuild locations. Set `XDK` before building if your Xbox SDK is installed elsewhere.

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

The legacy CoD Xe solution in the repository root is optional for this install. It builds with `Release|Xbox 360` and supports other title-specific plugins. If CoD Xe is already installed, use a build that skips WaW multiplayer.

## Install on Xbox 360

1. Close World at War to the dashboard. Back up the existing DashLaunch configuration, any existing botloader files, and the game files listed below. If you have a previous install, back up its whole `_codxe/mods/bot_warfare` directory including the local profiles.
2. Copy the contents of the generated `Hdd/` directory to the console HDD root. This puts `botloader.xex` at `Hdd:\botloader.xex` and the patch in `Hdd:\bots\`. Use your own trusted file transfer method. Let each transfer finish before starting another.
3. Copy the contents of generated `Game/` to the World at War directory that contains `default_mp.xex`. This installs the two menu fastfiles, the root `ui_xp.cfg` redirect, and the mod scripts. Keep the stock executable in place. For a prior install, preserve the existing `profiles` directory and generated progression files.
4. In DashLaunch, select `Hdd:\botloader.xex` in one unused plugin slot. Keep your existing boot and network settings. Restart normally so the plugin can load, then launch World at War multiplayer. If another plugin already patches this same WaW executable, resolve that overlap before launching this build.
5. Open Multiplayer → System Link → Create Game. Use the **Bots** menu to choose Friends, Enemies, and difficulty. In a team match, Friends and Enemies are target team sizes, including humans already assigned to each side when the bots are added. Team fill runs once per match. After a match, verify rank and XP, return to the dashboard normally, and relaunch the title to check persistence.

The build creates an empty local profile directory. Each console generates its own data there. Sign into your own offline profile for a persistence test.

## Roll back

Quit the game to your dashboard. Restore your backed-up `ui_mp.ff`, `code_post_gfx_mp.ff`, the original root `ui_xp.cfg` if one was present, and any prior mod scripts. Keep a separate copy of your local profiles. Restore any prior patch file or remove the new one. If you installed a new botloader slot, restore that slot and restart normally. A fresh WaW launch releases the title's in-memory patch.

## Test status

The project has seen bots load and play on physical hardware, Domination bots resume moving after captures, and offline XP save across matches. The package includes the newer CTF scoring-route change. CTF pickup has been observed, and scoring with this latest change still needs a match test. To reproduce it, start 1v1 CTF on Dome, leave the bot's own flag at home, and let it carry your flag back to its scoring zone. Confirm the score increments.

Bomb plant and defuse, full HQ and Sabotage play, live FFA Friends behavior, and DLC play still need validation. War objectives, mixed-human team-fill validation, and the intermittent Airfield bot stalls remain open. If a title opens but bots and menus are missing, verify the executable revision, check for a competing WaW multiplayer plugin, and verify that the `Hdd/` and `Game/` trees went to their separate destinations.
