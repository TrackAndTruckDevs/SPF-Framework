# SPF Game Settings API

The SPF Game Settings API gives plugins access to the player's native game settings: graphics, audio, gameplay, interface, keys and buttons, controls, online and accessibility. Plugins can read a setting by name, list all the settings of a category, and change a setting for the session.

A plugin can use it, for example, to:

- follow the player's preferences, such as units, language, currency or clock format;
- adapt its behavior or its display to the current graphics, audio, camera or driving assistance settings;
- show which keys or controller buttons are assigned to a game function;
- check an option it depends on, and tell the player what to change;
- display, export or compare the player's settings;
- change an option for as long as the plugin runs, without losing the player's own value.

## Getting the API

```c
#include "SPF/SPF_API/SPF_Plugin.h"
#include "SPF/SPF_API/SPF_GameSettings_API.h"

const SPF_Core_API* s_core = NULL;

void OnActivated(const SPF_Core_API* core_api) {
    s_core = core_api;
    // s_core->gameSettings is now available
}
```

**Minimum version:** `gameSettings` was added after SPF 1.2.8, at the end of `SPF_Core_API`. Set `Info_SetMinFrameworkVersion` to the first release that has it. On an older framework, reading this member goes past the end of the structure.

## Example: follow the player's units

```c
void DrawSpeed(SPF_UI_API* ui, float speed_kmh) {
    char text[32];
    int mph = 0;
    s_core->gameSettings->GSet_GetInt("g_mph", &mph);  // Stays 0 (km/h) if the setting cannot be read.
    if (mph != 0) snprintf(text, sizeof(text), "%.0f mph", speed_kmh * 0.621371f);
    else          snprintf(text, sizeof(text), "%.0f km/h", speed_kmh);
    ui->UI_Text(text);
}
```

## Example: check a required option

```c
void DrawRequirements(SPF_UI_API* ui) {
    int mirrors = 0;
    if (s_core->gameSettings->GSet_GetInt("g_mirrors", &mirrors) && mirrors == 0) {
        ui->UI_TextWrapped("This plugin needs the mirrors: show them with F2 (Show/Hide Side Mirrors On-Screen).");
    }
}
```

If the setting cannot be read, `GSet_GetInt` returns `false` and no warning is shown: never report a problem you could not check.

## Example: change an option for the session

```c
void OnGameWorldReady(void) {
    // Shows speeds in mph. The player's value comes back when the plugin is unloaded or the game exits.
    s_core->gameSettings->GSet_SetInt("MyPlugin", "g_mph", 1, SPF_GSET_SCOPE_SESSION);
}
```

## Changing settings

The player always has priority over plugins.

| Way                       | Available to plugins | Written to                                      | Ends                                         |
| ------------------------- | -------------------- | ----------------------------------------------- | -------------------------------------------- |
| `SPF_GSET_SCOPE_SESSION`  | Yes, recommended     | Nothing                                         | When the plugin is unloaded or the game exits |
| `SPF_GSET_SCOPE_CONFIG`   | Yes, **dangerous**   | The game's own configuration file               | Never: it becomes the player's value         |
| Override (framework)      | No, player only      | `framework_settings.json`, for all the profiles | When the player changes it                   |

- **Session:** the game never saves a session value. Whenever it writes one of its configuration files, the framework gives it the player's values. A crash does not leave the value behind either.
- **Config:** it replaces the player's value for good, even after the plugin is removed. Use it only when the player asked for it. The global `config.cfg` is written at once; the settings of the profile (`g_...`, `s_...` and others) are written when the game next saves the profile.
- **Refused changes:** a plugin cannot change a setting that the player overrode, or gave a value to, in the framework's Game Settings window.
- **Options menu:** if the player changes the setting in the game afterwards, that becomes the player's value and the session value ends. Do not set a value again every frame.
- **Several plugins:** the last value applies. When that plugin is unloaded, the value of the other one comes back. The conflict is written to the log and marked in the Game Settings window, where the player can settle it with Override.
- **When:** change settings from `OnGameWorldReady` on. Loading a profile replaces the values set earlier.
- **Not supported:** settings from `controls.sii`, and read-only settings.
- **Effect:** a change goes through the game's own setter, like the `uset` console command. The value changes at once, but it only has an effect when the game reads it again:
    - _At once:_ `g_mph` switches the displayed speed between km/h and mph.
    - _Not by itself:_ `g_mirrors` does not show the on-screen mirrors by itself. On ETS2, the game replaces it with the value of `g_mirrors_visibility_setup` when the view changes. F2 writes both and refreshes the display.
    - _At startup:_ some options, such as graphics ones, may need a restart.

    Check in game that a setting has the effect you expect: a setter returning `true` only means that the value was stored.

## Key Concepts

1. **Names:** settings use their native name, as written in the game's `config.cfg` (`g_mirrors`, `s_master_volume`, `r_vsync`) and in the profile's `controls.sii` (`c_msens`, `any_shift`). The game cuts names to 31 characters; longer names are cut the same way before the lookup.
2. **Two sources:**
    - _Game memory_, for graphics, audio, gameplay, interface and most other options. This is the value the game currently uses.
    - _`controls.sii`_ of the active profile, for keys, buttons, axes, devices and constants such as sensitivities and dead zones. This is the state of the last save by the game, so it can be slightly behind. `GSet_IsLive` tells which source applies.
3. **When to read:** profile settings are loaded once the player has chosen a profile. Read from `OnGameWorldReady` on. There is no change notification: read the setting again whenever you need its current value. Reading a setting by name is cheap.
4. **Keys:** a key is returned as the game's raw expression, for example `keyboard.lshift?0 | keyboard.rshift?0`.
    - _Not assigned:_ a function shown as "N / A" in the menu still exists and its text is usually not empty, for example `semantical.wipersback?0`. It is assigned only if the text names a device, such as `keyboard.`, `mouse.` or `joy.`.
    - _Device not connected:_ the expression can name a controller that is not plugged in. The menu then shows "missing".
    - _More than the menu:_ this category holds every input function of the profile, including some that have no row on the Keys & Buttons page (menu navigation, debug camera).
5. **Categories:** they mirror the pages of the Options menu and are maintained by the framework, because the game does not expose them. A setting that is not classified is `SPF_GSET_CATEGORY_UNKNOWN` and can still be read.
6. **Unsupported game version:** if a game update moves the data, `GSet_IsReady` returns `false` and settings from game memory are reported as absent.
7. **A value is not always the effective state:** the API returns the value the game stores. Check how an option behaves in the Options menu before relying on it:
    - _Options that exclude each other:_ `s_noise_aero` (noise of the flowing air) has no effect while `s_noise_windows` (opened windows noise) is `1`. The game greys the option out but keeps its value at `1`, so read both.
    - _Inverted names:_ `s_suspend_sound` is `1` when the game is silent in the background, `r_far_shadow_disable` is `0` when far shadows are on, and `g_chat_partial_fade_out` is `0` when "Fade chat completely" is checked.
    - _Checked is not always `1`:_ `g_hud_speed_warning` reads `-1` when "Navigation speeding warning" is checked. Test a checkbox with `!= 0`, not `== 1`.
    - _Different scale:_ the menu can show another number than the stored value. Seen on ETS2: `g_truck_stability` is `0.5` when the menu shows 100%, and `g_road_events` is `0.45` for 15%.
    - _Separate mute:_ each volume has its own mute setting. Read both `s_master_volume` and `s_master_mute`, for example.

## Function Reference

---

### `bool GSet_IsReady(void)`

Tells whether settings in game memory can be read. Settings from `controls.sii` do not depend on it.

---

### `bool GSet_Exists(const char* name)`

Tells whether the setting can currently be read.

---

### `bool GSet_GetInt(const char* name, int* out_value)`

Reads an integer, or an on/off option (`0` or `1`). Returns `false` and leaves `out_value` untouched if the setting is absent or its text is not an integer. `"0.75"` is not an integer: use `GSet_GetFloat`.

---

### `bool GSet_GetFloat(const char* name, float* out_value)`

Reads a decimal number. Returns `false` and leaves `out_value` untouched if the setting is absent or its text is not a number.

---

### `int GSet_GetString(const char* name, char* out_buffer, int buffer_size)`

Copies the raw text, cut if the buffer is too small and always NUL-terminated.

- **Returns:** the full text length without the NUL, or `-1` if the setting is absent. Pass `NULL` and `0` to get the length only.

---

### `bool GSet_IsLive(const char* name)`

Returns `true` if the setting is read from game memory, `false` if it comes from `controls.sii` or is absent.

---

### `SPF_GSet_Category GSet_GetCategory(const char* name)`

Returns the Options page of the setting:

| Value                             | Page                                  |
| --------------------------------- | ------------------------------------- |
| `SPF_GSET_CATEGORY_UNKNOWN`       | Absent, or no row in the Options menu |
| `SPF_GSET_CATEGORY_GRAPHICS`      | Graphics                              |
| `SPF_GSET_CATEGORY_AUDIO`         | Audio                                 |
| `SPF_GSET_CATEGORY_GAMEPLAY`      | Gameplay                              |
| `SPF_GSET_CATEGORY_INTERFACE`     | Interface                             |
| `SPF_GSET_CATEGORY_KEYS_BUTTONS`  | Keys & Buttons                        |
| `SPF_GSET_CATEGORY_CONTROLS`      | Controls                              |
| `SPF_GSET_CATEGORY_ONLINE`        | Online                                |
| `SPF_GSET_CATEGORY_ACCESSIBILITY` | Accessibility                         |

A setting can exist without a row in the menu, for example `g_mirrors` (changed with a key) or `g_traffic` (only in `config.cfg`). It can be read but is `SPF_GSET_CATEGORY_UNKNOWN`, so do not send the player to an Options page for it.

A setting has one category, even if the menu shows it on two pages. `g_trans`, `g_adaptive_shift` and `g_intelligent_transmission` are on both Gameplay and Controls, and are reported as Gameplay. The camera options (`g_cam_*`, `g_camera_horizon_lock`, `c_minvert`) are on both Gameplay and Accessibility, and are also reported as Gameplay.

H-shifter positions are offset by one: `gear1` is "Shifter Position: Reverse", `gear2` is "Shifter Position: 1", and so on.

"Shifter Toggles use Switch Mode" has no setting of its own: it changes which function holds the button. When it is off, the button is in `gearsel1tgl`. When it is on, it is in `gearsel1on` (pressed) and `gearsel1off` (released). Shifter Toggle 2 uses the matching `gearsel2` names. If no button is assigned to a toggle, the mode cannot be read.

---

### `int GSet_GetCount(SPF_GSet_Category category)`

Lists the settings of a category, sorted by name, and returns how many there are. Each call rebuilds the list: do not call it every frame.

---

### `bool GSet_GetNameAt(SPF_GSet_Category category, int index, char* out_buffer, int buffer_size)`

Gives a name from the list built by the last `GSet_GetCount(category)`. Returns `false` if the index is out of range or the buffer is invalid.

```c
int count = s_core->gameSettings->GSet_GetCount(SPF_GSET_CATEGORY_AUDIO);
for (int i = 0; i < count; ++i) {
    char name[128];
    s_core->gameSettings->GSet_GetNameAt(SPF_GSET_CATEGORY_AUDIO, i, name, sizeof(name));
}
```

---

### `int GSet_GetDefault(const char* name, char* out_buffer, int buffer_size)`

Reads the game's default value as text. Same return value as `GSet_GetString`; also `-1` for settings from `controls.sii`.

---

### `bool GSet_CanSet(const char* pluginName, const char* name)`

Tells whether this plugin can currently change the setting. `false` if it is absent, comes from `controls.sii` or is read-only, if the player decided its value, or if this game version does not support changes.

---

### `bool GSet_SetInt(const char* pluginName, const char* name, int value, SPF_GSet_Scope scope)`
### `bool GSet_SetFloat(const char* pluginName, const char* name, float value, SPF_GSet_Scope scope)`
### `bool GSet_SetString(const char* pluginName, const char* name, const char* value, SPF_GSet_Scope scope)`

Changes the value of a setting at once; see _Effect_ above for when the game uses it. Returns `false` if the change was refused (see `GSet_CanSet`), if the value does not suit the type of the setting, or, with `SPF_GSET_SCOPE_CONFIG`, if the game does not save this setting. The value is not checked against the range allowed by the Options menu.

---

### `bool GSet_Restore(const char* pluginName, const char* name)`

Ends the session value this plugin gave to a setting. Done automatically when the plugin is unloaded. Returns `false` if there is none. Permanent changes are not undone.
