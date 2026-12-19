/**
 * @file ExampleGameSettingsAPI.hpp
 * @brief Complete example of the SPF Game Settings API — check the player's game options.
 *
 * @details Shows one possible use (warn the player when a required game option is
 * off), a lookup by native name, and a browser of settings per Options page.
 *
 * DEVELOPER NOTE: To make your plugin depend on a game option, copy RenderRequirement.
 */
#pragma once

#include "SPF/SPF_API/SPF_UI_API.h"

namespace ExamplePlugin {

/**
 * @brief Renders the Game Settings tab.
 * @details Requires g_ctx.gameSettingsAPI (cached in OnActivated).
 */
void RenderGameSettingsTab(SPF_UI_API* ui, void* user_data);

}  // namespace ExamplePlugin
