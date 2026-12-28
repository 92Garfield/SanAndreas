# HitboxTest

Draws the game's collision shapes as wireframes, with an optional fill. GTA San Andreas **1.0 US** only.

**F9** turns the wireframes on and off. They start on. **F8** opens the settings menu.

| Colour | Shows |
|---|---|
| Red | Peds and CJ: the spheres used for bullet hits on the body |
| Magenta | Ped heads |
| Green | Vehicles: collision spheres, boxes and mesh |
| Cyan | Vehicle fuel tanks: a player's shot within 25 cm of the fuel cap destroys the vehicle |
| Yellow | Objects such as lamp posts and crates |
| Blue | Mission areas: boxes in which a script looks for CJ or his vehicle, including invisible ones |
| Orange | Race checkpoints: the same kind of box, at an active checkpoint |
| White | Building entrances |
| Purple | Graffiti: the spray has to come within 0.5 m of the centre of the tag |
| Pink | World: everything solid that is part of the map, such as walls, floors, ceilings, roads and terrain, including invisible walls |

Blue and orange boxes appear only while a script is testing them. Areas over 50 m and areas set at an angle are not shown.

It draws what is on screen and within the set distance of the player. Wheels are not drawn. World shapes are drawn as outlines: lines that only divide a flat surface are left out.

## Menu (F8)

Up/Down selects a row, Left/Right changes it. Hold a key to repeat. While the menu is open, the arrow keys don't move CJ. **F7** switches the selected hitbox type between x-ray and depth. **F6** switches whether Left/Right changes the lines or the fill. Hitbox types show both: `lines / fill`.

| Setting | Range | Step | Default |
|---|---|---|---|
| Distance | 1-300 m | 1 | 40 |
| Sphere density | 1-10 | 1 | 1 |
| Box density | 0-10 | 1 | 0 |
| Line alpha, one for each type in the table above | 0-100 % | 5 | 100 |
| Fill alpha, one for each type in the table above | 0-100 % | 5 | 0 |
| Depth mode, one for each type in the table above | x-ray / depth | F7 | x-ray, World: depth |

Sphere density 1 draws one ring per axis. Each level adds one more evenly spaced ring per axis, up to 10. Box density 0 draws only the outline; each level adds one evenly spaced ring per axis, which makes a grid on every side. A type with both alphas at 0 % is skipped completely. Where filled shapes overlap, the colour gets stronger.

- **x-ray:** lines and fill show through everything.
- **depth:** lines and fill are hidden behind anything closer to the camera. Shapes inside a model, such as ped spheres, are then mostly covered by the model itself.

The settings are saved in `HitboxTest.ini`, in the same folder as the installed `.asi`, one second after the last change. Delete that file to go back to the defaults. You can also edit it while the game is closed: alpha is in percent, and for the depth entries 0 is x-ray and 1 is depth. The F9 state is not saved: the wireframes always start on.

## Install

Copy `HitboxTest.SA.asi` to `_game\modloader\HitboxTest\`. Delete that folder to remove the mod and its settings.

## Build

Close the game, then run `src\build.cmd`. It needs Visual Studio 2022 Build Tools (C++) and `tools\plugin-sdk` with its built `Plugin.lib`. Copy the new `.asi` over the installed one afterwards.

The script compiles every `.cpp` file in `src`, so new files need no change there.

## Source files

| File in `src` | Job |
|---|---|
| `Main.cpp` | Entry point: creates the mod |
| `HitboxTest` | Owns all parts and connects them to the game's events. F9 key |
| `Settings.h` | Defaults and colours |
| `SettingsOptions` | The list of settings with their ranges, used by the menu and the file |
| `SettingsMenu` | The F8 menu and its keys |
| `SettingsFile` | Loads and saves `HitboxTest.ini` |
| `EntityHitboxes` | Peds, heads, vehicles, fuel tanks and objects |
| `PlaceHitboxes` | Entrances, graffiti, mission areas and race checkpoints |
| `WorldHitboxes` | Walls, floors, ceilings, roads and terrain |
| `CollisionShapes` | Draws the spheres and boxes of a collision model, for `EntityHitboxes` and `WorldHitboxes` |
| `ScriptAreaTracker` | Script engine hooks that find the mission and race areas |
| `WireframeRenderer` | Turns spheres and boxes into lines and triangles and draws them |
| `Geometry.h`, `KeyPress.h`, `ScopedRenderState.h` | Small helpers |

To add a hitbox type: add it to `Settings.h`, add it to the list in `SettingsOptions.cpp`, and draw it in `EntityHitboxes`, `PlaceHitboxes` or `WorldHitboxes`.
