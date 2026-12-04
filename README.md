# roblox-external

external overlay base for roblox. pretty shitcoded and nothing special, just a base to build on or learn from. the cool part is it auto-fetches offsets from [imtheo.lol](https://offsets.imtheo.lol) so it updates itself when roblox updates, no need to manually find new offsets every patch.

made for learning and research purposes. if you're trying to understand how external overlays, memory reading, or world-to-screen projection works, this is a decent starting point.

## features

- **auto-updating offsets** – grabs the latest offsets from imtheo.lol based on your installed roblox version
- **esp** – box, name, health bar with hp text, snaplines, distance, skeleton (r15 + r6)
- **aimbot** – camera aimbot with smoothing, fov circle, sticky aim, customizable hotkey with hold/toggle mode
- **overlay** – transparent gdi overlay, doesn't steal focus from roblox
- **menu** – toggle with INSERT, draggable, tabbed (esp + aimbot), click-through when closed

## how to use

1. grab `roblox_external.exe` from [releases](../../releases)
2. open roblox and join a game
3. run `roblox_external.exe` (run as admin)
4. press INSERT to open the menu

or build it yourself:

1. open `roblox-external.sln` in visual studio
2. set to Release x64
3. build

## how it works

- reads roblox process memory externally using `ReadProcessMemory` (no injection, no driver)
- finds the game's DataModel through VisualEngine → FakeDataModel → RealDataModel
- reads player positions from HumanoidRootPart → Primitive → position at offset 0x11C
- projects 3d positions to 2d screen using the view matrix from VisualEngine
- draws everything on a transparent overlay window using GDI pixel rendering + UpdateLayeredWindow

## project structure

```
src/
  main.cpp          – entry point, overlay window, main loop
  core/
    types.h         – vec3, vec2, mat4
    memory.h/.cpp   – process memory reader
    offsets.h       – auto-fetched offsets parser
  render/
    render.h/.cpp   – gdi pixel rendering, world-to-screen
  ui/
    ui.h/.cpp       – esp, aimbot, menu
  utils/
    console.h/.cpp  – colored console output
```

## updating

offsets update automatically. if roblox moves to a new version and imtheo.lol has the offsets, it just works. if the offset site is down or missing your version, it won't launch until they're available.

## disclaimer

this is for educational and research purposes only. use at your own risk.
