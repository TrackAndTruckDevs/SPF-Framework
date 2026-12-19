/**
 * @file GameSettingsDataFinder.cpp
 * @brief Implementation of the pattern searcher for the game's setting list.
 */

#include "SPF/Data/GameData/Finders/GameSettingsDataFinder.hpp"

#include "SPF/Data/GameData/Finders/ConsoleDataFinder.hpp"
#include "SPF/Utils/FinderLog.hpp"
#include "SPF/Utils/PatternFinder.hpp"

#include <cstddef>
#include <cstdint>

namespace SPF::Data::GameData::Finders {

using namespace SPF::Utils;

bool GameSettingsDataFinder::TryFind() {
  if (m_isReady) return true;

  FinderLog log(GetName());

  // ── Phase 1: list head, name and next (from the console command registry) ──
  uintptr_t addrGetter = 0;
  {
    auto phase = log.MakePhase("Setting List");

    ConsoleDataFinder console;
    console.TryFind();

    m_listHeadAddr = console.GetScriptListHeadAddr();
    m_layout.name = console.GetScriptNameOffset();
    m_layout.next = console.GetScriptNextOffset();
    addrGetter = console.GetAndCacheValueAddr();

    phase.Step(m_listHeadAddr, "setting list head", "DATA");
    phase.StepOffset(m_layout.name, "setting name offset", "OFF");
    phase.StepOffset(m_layout.next, "setting next offset", "OFF");
    phase.Step(addrGetter, "GetAndCacheValue", "FN");
    if (phase.HasFailure()) addrGetter = 0;
  }
  if (!addrGetter) return log.Finish(false);

  // ── Phase 2: value fields (from the body of GetAndCacheValue) ──
  {
    auto phase = log.MakePhase("Setting Value Layout");
    constexpr size_t kGetterSize = 224;

    /*
     * Forwarding pointer, tested first.
     *
     * /--- (eurotrucks2.exe 2026-12) Fun:(GetAndCacheValue[1401d3180]) ---/
     * 1401d3186  48 83 B9 20 01 00 00 00       CMP qword ptr [RCX + 0x120],0x0
     */
    const uintptr_t addrParent = PatternFinder::Find(addrGetter, kGetterSize, "48 83 ?? ?? ?? ?? ?? 00");
    if (phase.Step(addrParent, "parent check", "RT")) {
      m_layout.parent = PatternFinder::ReadInt32(addrParent + 3);
      phase.StepOffset(m_layout.parent, "setting parent offset", "OFF");
    }

    /*
     * "Number already cached" flag: it directly follows the current value text.
     *
     * /--- (eurotrucks2.exe 2026-12) Fun:(GetAndCacheValue[1401d3180]) ---/
     * 1401d31cc  80 BF 16 01 00 00 00          CMP byte ptr [RDI + 0x116],0x0
     */
    int32_t cachedFlag = 0;
    const uintptr_t addrCached = PatternFinder::Find(addrGetter, kGetterSize, "80 ?? ?? ?? ?? ?? 00");
    if (phase.Step(addrCached, "cached flag check", "RT")) {
      cachedFlag = PatternFinder::ReadInt32(addrCached + 2);
      phase.StepOffset(cachedFlag, "cached flag offset", "OFF");
    }

    /*
     * Read-only flag: it selects the default text.
     *
     * /--- (eurotrucks2.exe 2026-12) Fun:(GetAndCacheValue[1401d3180]) ---/
     * 1401d31ff  0F B6 9E A1 00 00 00          MOVZX EBX,byte ptr [RSI + 0xa1]
     * 1401d3206  E8 ...                        CALL errno
     */
    const uintptr_t addrFlag = PatternFinder::Find(addrGetter, kGetterSize, "0F B6 ?? ?? ?? ?? ?? E8");
    if (phase.Step(addrFlag, "read-only flag load", "RT")) {
      m_layout.readOnlyFlag = PatternFinder::ReadInt32(addrFlag + 3);
      phase.StepOffset(m_layout.readOnlyFlag, "read-only flag offset", "OFF");
    }

    /*
     * The two value texts: ECX = default, replaced by EAX = current when the flag is 0.
     *
     * /--- (eurotrucks2.exe 2026-12) Fun:(GetAndCacheValue[1401d3180]) ---/
     * 1401d320d  B9 28 00 00 00                MOV ECX,0x28
     * 1401d3212  C7 00 00 00 00 00             MOV dword ptr [RAX],0x0
     * 1401d3218  B8 B1 00 00 00                MOV EAX,0xb1
     * 1401d321d  0F 44 C8                      CMOVZ ECX,EAX
     */
    const uintptr_t addrTexts = PatternFinder::Find(addrGetter, kGetterSize, "B9 ?? ?? ?? ?? C7 00 00 00 00 00 B8 ?? ?? ?? ?? 0F 44 C8");
    if (phase.Step(addrTexts, "value text selection", "RT")) {
      m_layout.defaultText = PatternFinder::ReadInt32(addrTexts + 1);
      m_layout.currentText = PatternFinder::ReadInt32(addrTexts + 12);
      phase.StepOffset(m_layout.defaultText, "default text offset", "OFF");
      phase.StepOffset(m_layout.currentText, "current text offset", "OFF");
    }

    m_layout.textCapacity = cachedFlag - m_layout.currentText;
    const bool saneCapacity = m_layout.textCapacity >= 16 && m_layout.textCapacity <= 256;
    phase.StepOffset(saneCapacity ? m_layout.textCapacity : 0, "value text capacity", "SIZE");

    m_isReady = !phase.HasFailure() && saneCapacity;
  }

  if (m_isReady) FindWriteAccess(log);

  return log.Finish(m_isReady);
}

void GameSettingsDataFinder::FindWriteAccess(FinderLog& log) {
  auto phase = log.MakePhase("Setting Write Access");

  /*
   * Setter used by `uset`: it forwards to the parent through the virtual table.
   *
   * /--- (eurotrucks2.exe 2026-12) Fun:(CVar_SetValue[140326b50]) ---/
   * 140326b8d  48 8D 0D ...                  LEA RCX,"[cvar] %s is read only."
   * 140326bca  FF 50 08                      CALL qword ptr [RAX + 0x8]
   */
  int32_t setterSlot = 0;
  const uintptr_t addrReadOnly = PatternFinder::FindFunctionByString("[cvar] %s is read only.", false);
  if (phase.StepOptional(addrReadOnly, "read-only message", "REF")) {
    const uintptr_t addrCall = PatternFinder::Find(addrReadOnly, 96, "FF 50 ??");
    if (phase.StepOptional(addrCall, "virtual setter call", "RT")) {
      setterSlot = PatternFinder::ReadInt8(addrCall + 2);
      phase.StepOffsetOptional(setterSlot, "virtual setter slot", "OFF");
    }
  }

  /*
   * Only function that writes settings to a file: bool Save(stream, file).
   *
   * /--- (eurotrucks2.exe 2026-12) Fun:(SaveSettings[1401d1200]) ---/
   * 1401d1242  48 8D 0D ...                  LEA RCX,"storing cvars"
   * 1401d1286  40 38 AB A0 00 00 00 74 ..    CMP byte ptr [RBX + 0xa0],BPL ; JE   (not saved)
   * 1401d1298  39 B3 A4 00 00 00 75 ..       CMP dword ptr [RBX + 0xa4],ESI ; JNE  (other file)
   */
  int32_t savedFlag = 0;
  int32_t file = 0;
  const uintptr_t addrStoring = PatternFinder::FindFunctionByString("storing cvars", false);
  if (phase.StepOptional(addrStoring, "saving message", "REF")) {
    m_saveAddr = PatternFinder::GetFunctionStart(addrStoring);
    phase.StepOptional(m_saveAddr, "save function", "FN");

    const uintptr_t addrSaved = PatternFinder::Find(addrStoring, 160, "40 38 ?? ?? ?? ?? ?? 74");
    if (phase.StepOptional(addrSaved, "saved flag check", "RT")) {
      savedFlag = PatternFinder::ReadInt32(addrSaved + 3);
      phase.StepOffsetOptional(savedFlag, "saved flag offset", "OFF");
    }
    const uintptr_t addrFile = PatternFinder::Find(addrStoring, 160, "39 ?? ?? ?? ?? ?? 75");
    if (phase.StepOptional(addrFile, "file check", "RT")) {
      file = PatternFinder::ReadInt32(addrFile + 2);
      phase.StepOffsetOptional(file, "file offset", "OFF");
    }
  }

  /*
   * Save of the global config.cfg: the caller that passes file 0. It takes no argument.
   *
   * /--- (eurotrucks2.exe 2026-12) Fun:(SaveGlobalConfig[14042a900]) ---/
   * 14042a9ef  33 D2                         XOR EDX,EDX
   * 14042a9f1  C7 40 30 01 00 00 00          MOV dword ptr [RAX + 0x30],0x1
   * 14042a9f8  48 8B CB                      MOV RCX,RBX
   * 14042a9fb  E8 ...                        CALL SaveSettings
   */
  if (m_saveAddr != 0) {
    for (const uintptr_t call : PatternFinder::FindCallXrefs(m_saveAddr)) {
      if (PatternFinder::FindBackward(call, 16, "33 D2") == 0) continue;
      m_saveGlobalAddr = PatternFinder::GetFunctionStart(call);
      break;
    }
    phase.StepOptional(m_saveGlobalAddr, "global save function", "FN");
  }

  /*
   * Value type, set when `uset` creates an unknown setting.
   *
   * /--- (eurotrucks2.exe 2026-12) Fun:(FindOrCreate[1401d1470]) ---/
   * 1401d14cb  89 83 90 00 00 00             MOV dword ptr [RBX + 0x90],EAX
   * 1401d14d1  48 89 83 98 00 00 00          MOV qword ptr [RBX + 0x98],RAX
   */
  const uintptr_t addrUset = PatternFinder::FindFunctionByString("uset: wrong param count", false);
  const uintptr_t addrCreateCall = addrUset != 0 ? PatternFinder::Find(addrUset, 128, "E8 ?? ?? ?? ?? 48 8B") : 0;
  if (phase.StepOptional(addrCreateCall, "find-or-create call", "REF")) {
    const uintptr_t addrType = PatternFinder::Find(PatternFinder::GetRipAddress(addrCreateCall, 1, 5), 160, "89 ?? ?? ?? ?? ?? 48 89 ?? ?? ?? ?? ??");
    if (phase.StepOptional(addrType, "type store", "RT")) {
      m_layout.type = PatternFinder::ReadInt32(addrType + 2);
      phase.StepOffsetOptional(m_layout.type, "type offset", "OFF");
    }
  }

  // All or nothing: without the save function, a temporary value could reach the player's files.
  if (setterSlot > 0 && savedFlag > 0 && file > 0 && m_saveAddr != 0 && m_saveGlobalAddr != 0) {
    m_layout.setterSlot = setterSlot;
    m_layout.savedFlag = savedFlag;
    m_layout.file = file;
  }
}

}  // namespace SPF::Data::GameData::Finders
