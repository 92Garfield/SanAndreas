# NaviTheNavi

Shows the remaining collectibles on the map and minimap, and draws a street route to your map marker or to a target it picks itself. GTA San Andreas **1.0 US** only.

## Collectibles

| Key on the map screen | Type | Marker |
|---|---|---|
| **1** | Tags | Green circle |
| **2** | Snapshots | Blue square |
| **3** | Horseshoes | Yellow diamond |
| **4** | Oysters | Pink triangle, pointing up |
| **5** | Stunt jumps | Orange triangle, pointing down |
| **0** | All on, or all off if all are on | |

The number keys work only while the map screen is open. The panel at the top right shows how many are left. Collected items disappear. A stunt jump counts as done once it is landed; its marker is at the take-off point.

The minimap shows the same types within its range. The choice is saved in `NaviTheNavi.ini`, in the same folder as the installed `.asi`.

## Route

Set the map marker as usual, with the right mouse button or **T** on the map screen. If it is close to a visible collectible, it jumps onto it.

- **Thick purple line:** the way along the streets. It starts at your position and is searched again if you leave it by more than 40 m.
- **Thin, fainter line:** the direct line where there is no street, for example the last metres to a collectible.

In cars and on motorbikes the route obeys one-way streets, unless that would mean a very long detour. On foot and on bicycles it does not. In boats, trains and aircraft it is a direct line. The route disappears within 20 m of the marker.

## Automatic route

| Key on the map screen | Option | Leads to |
|---|---|---|
| **6** | Route: mission | The coloured blips of the running mission, side missions included |
| **7** | Route: taxi | The passenger or the destination during the taxi job |
| **8** | Route: collectible | The remaining collectibles of the types switched on with 1 to 5 |

All three are off at first. With several on, the route goes to the closest target of all of them, measured in a direct line. It changes to another one only if that is at least 50 m closer, or if the current one is gone.

Your own map marker always comes first. Remove it to return to the automatic route.

## Limits

- The automatic route finds only mission targets with a plain coloured blip, not those with their own icon. If a mission has several blips, the closest one can be an enemy.
- Without a running mission, the mission option has no target. It does not lead to mission starts.
- The streets come from `data\Paths\NODES*.DAT`. A map mod that replaces them only inside an `.img` file is not taken into account.
- The route follows the game's traffic network, so some dirt tracks and paths are missing.
- The panel is drawn above the mouse pointer.

## Install

Copy `NaviTheNavi.SA.asi` to `_game\modloader\NaviTheNavi\`. Delete that folder to remove the mod and its settings.

## Build

Close the game, then run `src\build.cmd`. It needs Visual Studio 2022 Build Tools (C++) and `tools\plugin-sdk` with its built `Plugin.lib`. Copy the new `.asi` over the installed one afterwards.

`src\test\build.cmd` builds and runs a test of the street data and the route search, without starting the game.

## Source files

| File in `src` | Job |
|---|---|
| `Main.cpp` | Entry point: creates the mod |
| `NaviTheNavi` | Owns all parts and connects them to the game's events |
| `StreetGraph` | Reads the street network and finds the street nearest to a position |
| `RouteFinder` | Finds the shortest way (A* search) |
| `AutoTargets` | Lists the mission, taxi and collectible targets for the automatic route |
| `Navigator` | Follows the map marker or the closest automatic target, and keeps the route up to date |
| `Collectibles` | Lists what is still to be collected |
| `MapDrawing` | Draws lines and markers on the minimap and the map screen |
| `MapPanel` | The panel on the map screen and its keys |
| `Settings.h`, `SettingsFile` | Names, colours and shapes; loads and saves `NaviTheNavi.ini` |
| `KeyPress.h`, `ScopedRenderState.h` | Small helpers |
