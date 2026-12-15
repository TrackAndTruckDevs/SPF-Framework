#pragma once

#include "SPF/SPF_API/SPF_GameSettings_API.h"

namespace SPF::Modules::API {
class GameSettingsApi {
 public:
  static void FillGameSettingsApi(SPF_GameSettings_API* api);

 private:
  static bool GSet_IsReady();
  static bool GSet_Exists(const char* name);
  static bool GSet_GetInt(const char* name, int* out_value);
  static bool GSet_GetFloat(const char* name, float* out_value);
  static int GSet_GetString(const char* name, char* out_buffer, int buffer_size);
  static bool GSet_IsLive(const char* name);
  static SPF_GSet_Category GSet_GetCategory(const char* name);
  static int GSet_GetCount(SPF_GSet_Category category);
  static bool GSet_GetNameAt(SPF_GSet_Category category, int index, char* out_buffer, int buffer_size);
};
}  // namespace SPF::Modules::API
