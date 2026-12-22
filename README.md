# Auto Macro

Auto Macro searches for a Geometry Dash route with a fast reachability model, then replays candidate routes in the game. It only exports a `.gdr` macro after Geometry Dash confirms the run is a complete clear.

## Use

Open a level and press **Play** to open Auto Macro's mode picker:

- **Normal** starts manual play.
- **Replay** plays a saved route for the level.
- **Solve** searches for a route and starts as soon as you press **Generate**.

In **Replay** or **Solve**, turn on **Coins** to find a route that collects every coin. **Replay** also needs a saved route for the selected coin setting, so solve the level first if that route is missing.

Geometry Dash replays candidate routes to verify them and repair differences between the search model and the game. After Geometry Dash confirms a full clear, Auto Macro saves the `.gdr` to Eclipse Menu's replay folder at `%LOCALAPPDATA%\GeometryDash\geode\mods\eclipse.eclipse-menu\replays`. If that level already has a file with the same name, Auto Macro adds `_2`, `_3`, and so on instead of replacing it. The final visible replay starts at 8x. **PageDown** slows it and **PageUp** speeds it up, one step at a time, to a maximum of 16x. **F2** pauses or resumes, **F7** restarts the replay, and **F9** returns to the level screen; these keybinds can be changed in Auto Macro's Geode settings. Normal manual play stays at 1x.

The current solver targets Geometry Dash 2.2091 on Geode 6.1.0. Platformer levels and some unusual or nondeterministic custom mechanics are not reliably supported. A route is never considered complete until Geometry Dash clears it during replay verification.

## Build

Requires Geode SDK 6.1.0, Geode CLI 4, CMake, and Visual Studio's C++ workload.

```powershell
geode build
```

The build also produces the standalone `leveldp` search tool under `build-modern\gdsolver_dp\Release`. The Geode mod currently calls the same core in-process so it can pass level data and verification results directly.

## Solver source

The rebuilt solver core is based on the MIT-licensed GD Solver project at commit `b177d75a490464850a6792c65dbff9295ed60974`. See [`vendor/gdsolver/LICENSE`](vendor/gdsolver/LICENSE) and [`THIRD_PARTY.md`](THIRD_PARTY.md). 
