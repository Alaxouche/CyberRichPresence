# Cyber Rich Presence

Discord Rich Presence for Cyberpunk 2077. Everything shown on Discord comes from one INI file:
texts, images, buttons, app name. Inspired by doodlum's Skyrim Discord Rich Presence.

## Requirements

- [RED4ext](https://github.com/WopsS/RED4ext)
- [redscript](https://github.com/jac3km4/redscript)

There are two builds, one for game version 2.31 and one for 2.5. Use the one that matches your game.

## Install

Extract the zip into the game folder, or install it with your mod manager.

## Configuration

Edit `red4ext/plugins/CyberRichPresence/CyberRichPresence.ini`. It reloads while the game is running.

| Section | What it does |
|---|---|
| `[Application]` | `ApplicationID` is the Discord app (images and default name). `Name` is the name after "Playing". |
| `[Options]` | `Enabled`, `UpdateInterval` (seconds), `LogUpdates` (writes every update to the log). |
| `[Images]` | `Known` lists the image keys uploaded to the app. Unknown keys are skipped. |
| `[Default]` | Values used by every context unless the context sets its own. |
| `[Buttons]` | Two buttons max. Label up to 32 characters, URL must start with `https://`. |
| `[Contexts]` | `Order` is the list of contexts. The first one that matches is shown. |
| `[Context.Name]` | `When` plus any of: `Details`, `State`, `LargeImage`, `LargeText`, `SmallImage`, `SmallText`, buttons, `Timer`, `ActivityType`, `Stats`, `Enabled`, `Hide`. |
| `[Stats]` | Rotates button 1 through `Stat1`, `Stat2`... every `Duration` seconds. Turn on with `Stats = true`. |
| `[Messages]` | Text sent by other mods, shown for `Duration` seconds. |
| `[Map.Name]` | Lookup table used by the `map=Name` filter. |

### Templates

- `{level}` inserts a variable. If it's empty, that option is skipped.
- `{level?}` inserts it or nothing.
- `a || b || c` uses the first option that works.
- Filters: `{district:lower}`, `{district:upper}`, `{district:id}`, `{lifepath_id:map=Lifepath}`.

Example: `Driving the {vehicle} at {speed_kmh} km/h || Driving`

### Conditions

`When = driving, moving` means both must be set. `!name` means empty, `name=value` and `name!=value` compare.

### Variables

| Variable | Value |
|---|---|
| `in_game` | 1 once a save is loaded |
| `level`, `street_cred`, `health`, `max_health`, `armor`, `eddies` | numbers |
| `gender_id` | `male` or `female` |
| `lifepath`, `lifepath_id` | game name, and `nomad` / `streetkid` / `corporate` |
| `district`, `subdistrict`, `district_id`, `subdistrict_id` | current location |
| `quest`, `objective`, `quest_type_id` | tracked quest |
| `in_vehicle`, `driving`, `moving`, `reversing` | 1 or empty |
| `vehicle`, `vehicle_kind`, `speed_kmh`, `speed_mph` | current vehicle |
| `radio`, `pocket_radio`, `radio_station`, `radio_song` | radio |
| `in_combat`, `weapon`, `dead` | combat |
| `time`, `night` | in-game time |
| `main_menu`, `pause_menu`, `death_menu`, `map_menu`, `hub_menu`, `photo_mode` | open menus |
| `context`, `game_version`, `mod_version` | misc |

### Good to know

- You can't see your own buttons on Discord. Other people can.
- Discord may ignore `Name` and show the app name instead. To be sure, create a Discord app with the name you want and put its ID in `ApplicationID`.
- Images are the app's Art Assets in the Discord developer portal. A direct `https://` image link also works.

## For mod authors

```swift
CRP_Message("Bought a Quadra Turbo-R");
CRP_SetFlag("my_flag", true);
```

Flags can be used in any `When`.

## Building

You need Visual Studio 2022 (or its build tools) and CMake.

```powershell
git clone --recursive https://github.com/Alaxouche/CyberRichPresence.git
cd CyberRichPresence
pwsh -File build.ps1
```

Zips go to `dist/`. Options: `-Games 2.50`, `-CMake <path to cmake.exe>`, `-VsInstance <path to the VS install>`.

## Credits

- doodlum for the Skyrim mod this is based on
- Marco4413 for CP77-DiscordRPC2 and the default "Cyberpunk 2077" Discord app
- WopsS and the RED4ext team
