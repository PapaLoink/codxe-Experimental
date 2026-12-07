# CoD Xe Experimental

> [!CAUTION]
> **Do not install or use this project until this notice is removed.** A fresh install on a second physical Xbox 360 is planned. Public installation is on hold until that test is complete.

This fork develops offline bots and persistent progression for Xbox 360 System Link multiplayer. The first target is **Call of Duty: World at War multiplayer TU7** on a physical Xbox 360. Broader game support is a project goal.

## World at War

- Play System Link with configurable bots, loadouts, difficulty, and objective behavior.
- Edit classes and keep offline multiplayer rank and XP on the console.
- Build the install from your own matching TU7 files. The repository contains source, menu and callback deltas, and a local package builder.

[Build, install, and restore World at War](waw-offline/README.md) · [Test status and troubleshooting](waw-offline/README.md#test-status)

The tested setup uses two DashLaunch plugins. The older `codxe.xex` built from this fork handles its other supported titles and skips World at War multiplayer. The separate `botloader.xex` applies this project's WaW multiplayer patch. Current upstream CoD Xe uses per-title modules and is incompatible with this setup when its WaW multiplayer module is active. See [CoD Xe compatibility](waw-offline/README.md#cod-xe-compatibility) before changing your plugin setup.

## License and credits

CoD Xe was created by Michael Oliver. See the [MIT license](LICENSE). Xbox 360 and Call of Duty belong to their respective owners. The build uses a locally provisioned Xbox 360 SDK and game files from your own copy.
