#include "SPF/Modules/API/GameSettingsApi.hpp"

#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"
#include "SPF/Data/GameData/GameSettingsService.hpp"
#include "SPF/SPF_API/SPF_GameSettings_API.h"
#include "SPF/SPF_API/SPF_Plugin.h"
#include "SPF/Utils/CBuffer.hpp"

#include <cstddef>
#include <optional>
#include <string>

namespace SPF::Modules::API {

using Data::GameData::GameSettingsService;
namespace GameSettings = Data::GameData::GameSettings;

// Plugins built against older headers rely on the position of existing members.
static_assert(offsetof(SPF_Core_API, gameSettings) > offsetof(SPF_Core_API, mail));
static_assert(offsetof(SPF_Core_API, gameSettings) + sizeof(void*) == sizeof(SPF_Core_API));

namespace {

std::optional<std::string> Get(const char* name) { return name ? GameSettingsService::GetInstance().Get(name) : std::nullopt; }

bool IsValid(SPF_GSet_Category category) { return category >= SPF_GSET_CATEGORY_UNKNOWN && category <= SPF_GSET_CATEGORY_ACCESSIBILITY; }

}  // namespace

bool GameSettingsApi::GSet_IsReady() { return GameSettingsService::GetInstance().IsReady(); }

bool GameSettingsApi::GSet_Exists(const char* name) { return Get(name).has_value(); }

bool GameSettingsApi::GSet_GetInt(const char* name, int* out_value) {
  const auto text = Get(name);
  return text && out_value && GameSettings::ParseInt(*text, *out_value);
}

bool GameSettingsApi::GSet_GetFloat(const char* name, float* out_value) {
  const auto text = Get(name);
  return text && out_value && GameSettings::ParseFloat(*text, *out_value);
}

int GameSettingsApi::GSet_GetString(const char* name, char* out_buffer, int buffer_size) {
  const auto text = Get(name);
  const int length = Utils::CopyToBuffer(text ? *text : std::string{}, out_buffer, buffer_size);
  return text ? length : -1;
}

bool GameSettingsApi::GSet_IsLive(const char* name) { return name && GameSettingsService::GetInstance().IsLive(name); }

SPF_GSet_Category GameSettingsApi::GSet_GetCategory(const char* name) { return name ? GameSettingsService::GetInstance().CategoryOf(name) : SPF_GSET_CATEGORY_UNKNOWN; }

int GameSettingsApi::GSet_GetCount(SPF_GSet_Category category) { return IsValid(category) ? GameSettingsService::GetInstance().Count(category) : 0; }

bool GameSettingsApi::GSet_GetNameAt(SPF_GSet_Category category, int index, char* out_buffer, int buffer_size) {
  if (!out_buffer || buffer_size <= 0) return false;
  const auto name = IsValid(category) ? GameSettingsService::GetInstance().NameAt(category, index) : std::nullopt;
  Utils::CopyToBuffer(name ? *name : std::string{}, out_buffer, buffer_size);
  return name.has_value();
}

void GameSettingsApi::FillGameSettingsApi(SPF_GameSettings_API* api) {
  if (!api) return;

  api->GSet_IsReady = &GameSettingsApi::GSet_IsReady;
  api->GSet_Exists = &GameSettingsApi::GSet_Exists;
  api->GSet_GetInt = &GameSettingsApi::GSet_GetInt;
  api->GSet_GetFloat = &GameSettingsApi::GSet_GetFloat;
  api->GSet_GetString = &GameSettingsApi::GSet_GetString;
  api->GSet_IsLive = &GameSettingsApi::GSet_IsLive;
  api->GSet_GetCategory = &GameSettingsApi::GSet_GetCategory;
  api->GSet_GetCount = &GameSettingsApi::GSet_GetCount;
  api->GSet_GetNameAt = &GameSettingsApi::GSet_GetNameAt;
}

}  // namespace SPF::Modules::API
