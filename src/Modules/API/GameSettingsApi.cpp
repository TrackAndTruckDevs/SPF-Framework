#include "SPF/Modules/API/GameSettingsApi.hpp"

#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"
#include "SPF/Data/GameData/GameSettingsService.hpp"
#include "SPF/SPF_API/SPF_GameSettings_API.h"
#include "SPF/SPF_API/SPF_Plugin.h"
#include "SPF/Utils/CBuffer.hpp"

#include <charconv>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <system_error>

namespace SPF::Modules::API {

using Data::GameData::GameSettingsService;
namespace GameSettings = Data::GameData::GameSettings;

// Plugins built against older headers rely on the position of existing members.
static_assert(offsetof(SPF_Core_API, gameSettings) > offsetof(SPF_Core_API, mail));
static_assert(offsetof(SPF_Core_API, gameSettings) + sizeof(void*) == sizeof(SPF_Core_API));

namespace {

std::optional<std::string> Get(const char* name) { return name ? GameSettingsService::GetInstance().Get(name) : std::nullopt; }

bool IsValid(SPF_GSet_Category category) { return category >= SPF_GSET_CATEGORY_UNKNOWN && category <= SPF_GSET_CATEGORY_ACCESSIBILITY; }

int CopyOrAbsent(const std::optional<std::string>& text, char* out_buffer, int buffer_size) {
  const int length = Utils::CopyToBuffer(text ? *text : std::string{}, out_buffer, buffer_size);
  return text ? length : -1;
}

// An empty plugin name stands for the player inside the service, so it is refused here.
bool IsPlugin(const char* pluginName) { return pluginName && *pluginName; }

bool Set(const char* pluginName, const char* name, const std::string& value, SPF_GSet_Scope scope) {
  if (!IsPlugin(pluginName) || !name || (scope != SPF_GSET_SCOPE_SESSION && scope != SPF_GSET_SCOPE_CONFIG)) return false;
  return GameSettingsService::GetInstance().Set(name, value, scope == SPF_GSET_SCOPE_CONFIG, pluginName);
}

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
  return CopyOrAbsent(Get(name), out_buffer, buffer_size);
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

int GameSettingsApi::GSet_GetDefault(const char* name, char* out_buffer, int buffer_size) {
  return CopyOrAbsent(name ? GameSettingsService::GetInstance().GetDefault(name) : std::nullopt, out_buffer, buffer_size);
}

bool GameSettingsApi::GSet_CanSet(const char* pluginName, const char* name) { return IsPlugin(pluginName) && name && GameSettingsService::GetInstance().CanSet(name, pluginName); }

bool GameSettingsApi::GSet_SetInt(const char* pluginName, const char* name, int value, SPF_GSet_Scope scope) { return Set(pluginName, name, std::to_string(value), scope); }

bool GameSettingsApi::GSet_SetFloat(const char* pluginName, const char* name, float value, SPF_GSet_Scope scope) {
  if (!std::isfinite(value)) return false;
  char text[64];
  const auto [end, error] = std::to_chars(text, text + sizeof(text), value, std::chars_format::fixed);
  return error == std::errc{} && Set(pluginName, name, std::string(text, end), scope);
}

bool GameSettingsApi::GSet_SetString(const char* pluginName, const char* name, const char* value, SPF_GSet_Scope scope) { return value && Set(pluginName, name, value, scope); }

bool GameSettingsApi::GSet_Restore(const char* pluginName, const char* name) { return IsPlugin(pluginName) && name && GameSettingsService::GetInstance().Release(name, pluginName); }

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
  api->GSet_GetDefault = &GameSettingsApi::GSet_GetDefault;
  api->GSet_CanSet = &GameSettingsApi::GSet_CanSet;
  api->GSet_SetInt = &GameSettingsApi::GSet_SetInt;
  api->GSet_SetFloat = &GameSettingsApi::GSet_SetFloat;
  api->GSet_SetString = &GameSettingsApi::GSet_SetString;
  api->GSet_Restore = &GameSettingsApi::GSet_Restore;
}

}  // namespace SPF::Modules::API
