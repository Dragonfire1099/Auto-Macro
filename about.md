# Auto Macro

Auto Macro searches for Geometry Dash input plans, then checks candidate routes by replaying them in the game. It saves a `.gdr` macro only after Geometry Dash confirms a full level clear.

## How to use

1. Open a level and press **Play**. Auto Macro's mode picker opens.
2. Choose a mode:
   - **Normal** starts ordinary manual play. Auto Macro stays idle.
   - **Replay** plays a solution previously saved for this level and coin choice. If no solution exists, choose **Solve** first.
   - **Solve** searches for a route. Press **Generate** to start. Geometry Dash then replays candidate routes to verify them and repair differences between the search model and the game.
3. In **Replay** or **Solve**, use the **Coins** toggle if the route should collect every coin. A solution for one coin setting is separate from a solution for the other.
4. Use the gear button to open Auto Macro's Geode settings and adjust the search or replay options.

When the game confirms a full clear, Auto Macro saves the `.gdr` file in Eclipse Menu's replay folder: `%LOCALAPPDATA%\GeometryDash\geode\mods\eclipse.eclipse-menu\replays`. If that level already has a file with the same name, Auto Macro adds `_2`, `_3`, and so on instead of replacing it. The final visible replay starts at **8x**. Press **PageDown** to slow it down or **PageUp** to speed it up, one step at a time (up to **16x**). These keys change replay speed; they do not change the route's physics. Normal manual play stays at 1x.

During a replay, the default **F2** key pauses or resumes, **F7** restarts the replay, and **F9** returns to the level screen. Keybinds can be changed in Auto Macro's Geode settings.

Platformer levels and some unusual or nondeterministic custom mechanics may not be supported. A route is not reported as cleared or saved until Geometry Dash itself confirms the replay.

Auto Macro uses the MIT-licensed GD Solver core. See `THIRD_PARTY.md` for attribution.
