/**
 * @file SPF_GameSettings_API.h
 * @brief API for reading and changing the player's native game settings.
 *
 * @details Gives plugins access to the player's graphics, audio, gameplay,
 *          interface, keys, controls, online and accessibility settings, by name
 *          or by category. Plugins can use it to follow the player's preferences,
 *          adapt to the current options, show key assignments, check an option
 *          they depend on, change an option for the session, and more.
 *
 *          Settings are addressed by their native name, as found in the game's
 *          config.cfg (g_mirrors, s_master_volume, r_vsync, ...) or in the
 *          profile's controls.sii (c_msens, any_shift, ...).
 *
 *          Two sources:
 *          - Game memory: graphics, audio, gameplay, interface... Always the value
 *            the game currently uses. GSet_IsLive returns true.
 *          - controls.sii of the active profile: keys, buttons, axes, devices and
 *            constants. Up to date as of the game's last save of that file.
 *            GSet_IsLive returns false.
 *
 * ================================================================================================
 * WHEN TO READ
 * ================================================================================================
 * Profile settings are loaded once the player has chosen a profile. Before that the
 * game holds default values. Read from OnGameWorldReady on, and read again whenever
 * the current value is needed: there is no change notification.
 *
 * ================================================================================================
 * CHANGING A SETTING
 * ================================================================================================
 * The player always comes first. Use SPF_GSET_SCOPE_SESSION: the value is set at once, never
 * reaches the player's files, and the player's value comes back when the plugin is unloaded or
 * the game exits. SPF_GSET_SCOPE_CONFIG replaces the player's own value for good: use it only
 * when the player asked for it.
 *
 * A change is refused when the player pinned the setting or chose a value in the framework's
 * Game Settings window. If the player changes the setting in the Options menu afterwards, the
 * player's choice stands: do not set the value again every frame.
 *
 * Only settings in game memory (GSet_IsLive) can be changed, from OnGameWorldReady on.
 *
 * The value changes at once, but it only has an effect when the game reads it again: at once for
 * g_mph, at startup for some graphics options. Setting g_mirrors alone does not show the mirrors.
 * Check in game that a setting has the effect you expect.
 *
 * ================================================================================================
 * USAGE EXAMPLE
 * ================================================================================================
 * @code
 * int mirrors = 0;
 * if (api->gameSettings->GSet_GetInt("g_mirrors", &mirrors) && mirrors == 0) {
 *     // Show: "Show the mirrors with F2"
 * }
 * @endcode
 *
 * ================================================================================================
 * ABI RULE
 * ================================================================================================
 * New function pointers are only APPENDED to the end of the SPF_GameSettings_API structure.
 * Never reorder or remove existing entries.
 */

#ifndef SPF_GAMESETTINGS_API_H
#define SPF_GAMESETTINGS_API_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @enum SPF_GSet_Category
 * @brief Page of the game's Options menu a setting belongs to.
 * @details Maintained by the framework, not by the game. A setting that is not
 *          classified, usually because the menu has no row for it, is UNKNOWN
 *          but can still be read.
 */
typedef enum SPF_GSet_Category {
  SPF_GSET_CATEGORY_UNKNOWN = 0,
  SPF_GSET_CATEGORY_GRAPHICS = 1,
  SPF_GSET_CATEGORY_AUDIO = 2,
  SPF_GSET_CATEGORY_GAMEPLAY = 3,
  SPF_GSET_CATEGORY_INTERFACE = 4,
  SPF_GSET_CATEGORY_KEYS_BUTTONS = 5,
  SPF_GSET_CATEGORY_CONTROLS = 6,
  SPF_GSET_CATEGORY_ONLINE = 7,
  SPF_GSET_CATEGORY_ACCESSIBILITY = 8
} SPF_GSet_Category;

/**
 * @enum SPF_GSet_Scope
 * @brief How long a change lasts.
 */
typedef enum SPF_GSet_Scope {
  /** Until the plugin is unloaded or the game exits. Recommended. */
  SPF_GSET_SCOPE_SESSION = 0,
  /** DANGEROUS: replaces the player's value in the game's configuration file, and stays after the plugin is removed. */
  SPF_GSET_SCOPE_CONFIG = 1
} SPF_GSet_Scope;

/**
 * @struct SPF_GameSettings_API
 * @brief Access to native game settings.
 */
typedef struct SPF_GameSettings_API {
  /**
   * @brief Tells whether settings held in game memory can be read.
   * @return false when this game version is not supported, and for a moment while the
   *         framework starts. Settings from controls.sii may still be available.
   */
  bool (*GSet_IsReady)(void);

  /**
   * @brief Tells whether a setting can currently be read.
   * @param name Native setting name. Names are cut to 31 characters, as the game does.
   */
  bool (*GSet_Exists)(const char* name);

  /**
   * @brief Reads a setting as an integer. Also suits on/off options: test
   *        them with != 0, as some read -1 when on.
   * @param name Native setting name.
   * @param out_value Receives the value. Untouched on failure.
   * @return false if the setting is absent or its text is not an integer ("0.75").
   */
  bool (*GSet_GetInt)(const char* name, int* out_value);

  /**
   * @brief Reads a setting as a decimal number.
   * @param name Native setting name.
   * @param out_value Receives the value. Untouched on failure.
   * @return false if the setting is absent or its text is not a number.
   */
  bool (*GSet_GetFloat)(const char* name, float* out_value);

  /**
   * @brief Reads the raw text of a setting.
   * @param name Native setting name.
   * @param out_buffer Receives the NUL-terminated text, cut if needed. May be NULL.
   * @param buffer_size Size of out_buffer in bytes.
   * @return Full text length without the NUL, or -1 if the setting is absent.
   */
  int (*GSet_GetString)(const char* name, char* out_buffer, int buffer_size);

  /**
   * @brief Tells where a setting is read from.
   * @return true: game memory. false: controls.sii, or the setting is absent.
   */
  bool (*GSet_IsLive)(const char* name);

  /**
   * @brief Options page of a setting.
   * @return SPF_GSET_CATEGORY_UNKNOWN if the setting is absent or not classified.
   */
  SPF_GSet_Category (*GSet_GetCategory)(const char* name);

  /**
   * @brief Lists the settings of a category and returns how many there are.
   * @details Rebuilds the list used by GSet_GetNameAt. Do not call it every frame.
   */
  int (*GSet_GetCount)(SPF_GSet_Category category);

  /**
   * @brief Name of a setting in the list built by the last GSet_GetCount(category).
   * @return false if index is out of range or the buffer is invalid.
   */
  bool (*GSet_GetNameAt)(SPF_GSet_Category category, int index, char* out_buffer, int buffer_size);

  /**
   * @brief Reads the game's default value of a setting as text.
   * @return Same as GSet_GetString. -1 too for settings from controls.sii.
   */
  int (*GSet_GetDefault)(const char* name, char* out_buffer, int buffer_size);

  /**
   * @brief Tells whether this plugin can currently change a setting.
   * @return false if the setting is absent, comes from controls.sii or is read-only, if the
   *         player decided its value, or if this game version does not support changes.
   */
  bool (*GSet_CanSet)(const char* pluginName, const char* name);

  /**
   * @brief Changes a setting. The effect shows when the game reads the setting again.
   * @param pluginName Name of the calling plugin.
   * @param name Native setting name.
   * @param value New value. It is not checked against the range the Options menu allows.
   * @param scope Use SPF_GSET_SCOPE_SESSION unless the player asked for a permanent change.
   * @return false if the change was refused: see GSet_CanSet. Also if the value does not suit
   *         the type of the setting.
   */
  bool (*GSet_SetInt)(const char* pluginName, const char* name, int value, SPF_GSet_Scope scope);
  bool (*GSet_SetFloat)(const char* pluginName, const char* name, float value, SPF_GSet_Scope scope);
  bool (*GSet_SetString)(const char* pluginName, const char* name, const char* value, SPF_GSet_Scope scope);

  /**
   * @brief Ends the session value this plugin gave to a setting.
   * @details The player's value comes back, or the value of another plugin that also changed it.
   *          Done automatically when the plugin is unloaded. Permanent changes are not undone.
   * @return false if this plugin has no session value for the setting.
   */
  bool (*GSet_Restore)(const char* pluginName, const char* name);
} SPF_GameSettings_API;

#ifdef __cplusplus
}
#endif

#endif  // SPF_GAMESETTINGS_API_H
