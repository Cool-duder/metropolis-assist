# Click Assist (Geode mod)

This mod snaps early clicks onto recorded timings. It works on every level, with one recording saved per level. Your old Metropolis recording from v1.0 is kept.

## Before building
In `mod.json`, `"geode"` is set to 6.0.0 and `"gd"` to 2.2091. If your in-game versions differ, change them to match.
You can check both in-game on the Geode button's main page.

## Build
**Option A, local (Windows):** install the Geode CLI and SDK (`geode sdk install`), Visual Studio 2022 with
"Desktop development with C++", and CMake. Then, in this folder:
```
geode build
```
The `.geode` file lands in `build/` and is installed automatically.

**Option B, no compiler:** push this folder to a GitHub repo. The included Actions workflow builds it.
Download the `.geode` file from the run's artifacts and drop it in
`Geometry Dash/geode/mods/`.

## Use
1. **Record:** set Mode = `record` and play Metropolis until you beat it. Practice mode with checkpoints
   works: presses past a checkpoint are discarded when you respawn there. On completion it saves the clicks in the mod's saved data.
2. **Assist:** switch Mode to `assist`. Aim very slightly early. Any press up to *Early window* ticks before a
   recorded click is held and fired on the exact tick. Other presses go through untouched.

| Window | Max delay added |
|---|---|
| 2 ticks | 8.3 ms |
| 3 ticks | 12.5 ms |
| 4 ticks | 16.7 ms |
| 6 ticks | 25 ms |

## Notes
- Only **early** clicks can be corrected. A late click has already happened, so nothing can be done with it.
- Click Between Steps: the mod hooks `handleButton`, which CBS still feeds, so they should coexist.
  If timing feels off, test once with CBS disabled.
- Runs done with this aren't legit completions and shouldn't be submitted to any list.
