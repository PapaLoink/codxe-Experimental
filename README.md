# CoD Xe Experimental

This fork develops offline bots and persistent progression for Xbox 360 System Link multiplayer. The first target is **Call of Duty: World at War multiplayer TU7** on a physical Xbox 360. Broader game support is a project goal.

## World at War

- Play System Link with configurable bots, loadouts, difficulty, and objective behavior.
- Edit classes and keep offline multiplayer rank and XP on the console.
- Build the install from your own matching TU7 files. The repository contains source, menu and callback deltas, and a local package builder.

[Build, install, and restore World at War](waw-offline/README.md) · [Test status and troubleshooting](waw-offline/README.md#test-status)

World at War multiplayer uses a separate botloader and title patch. The legacy CoD Xe project is in the root for the other titles it supports. Its World at War multiplayer module is disabled in this checkout. The WaW package can be built and run independently of CoD Xe.

## License and credits

CoD Xe was created by Michael Oliver. See the [MIT license](LICENSE). Xbox 360 and Call of Duty belong to their respective owners. The build uses a locally provisioned Xbox 360 SDK and game files from your own copy.
