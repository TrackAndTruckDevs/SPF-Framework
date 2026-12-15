/**
 * @file SPF_GameSettings_API.h
 * @brief API for reading the player's native game settings.
 *
 * @details Gives plugins read access to the player's graphics, audio, gameplay,
 *          interface, keys, controls, online and accessibility settings, by name
 *          or by category. Plugins can use it to follow the player's preferences,
 *          adapt to the current options, show key assignments, check an option
 *          they depend on, and more. Read-only: it never changes a setting.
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
 * @struct SPF_GameSettings_API
 * @brief Read access to native game settings.
 */
typedef struct SPF_GameSettings_API {
  /**
   * @brief Tells whether settings held in game memory can be read.
   * @return false when this game version is not supported. Settings from
   *         controls.sii may still be available.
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
} SPF_GameSettings_API;

#ifdef __cplusplus
}
#endif

#endif  // SPF_GAMESETTINGS_API_H
