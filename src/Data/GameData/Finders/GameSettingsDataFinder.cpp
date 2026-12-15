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
     * Flag selecting the default text.
     *
     * /--- (eurotrucks2.exe 2026-12) Fun:(GetAndCacheValue[1401d3180]) ---/
     * 1401d31ff  0F B6 9E A1 00 00 00          MOVZX EBX,byte ptr [RSI + 0xa1]
     * 1401d3206  E8 ...                        CALL errno
     */
    const uintptr_t addrFlag = PatternFinder::Find(addrGetter, kGetterSize, "0F B6 ?? ?? ?? ?? ?? E8");
    if (phase.Step(addrFlag, "use-default flag load", "RT")) {
      m_layout.useDefaultFlag = PatternFinder::ReadInt32(addrFlag + 3);
      phase.StepOffset(m_layout.useDefaultFlag, "use-default flag offset", "OFF");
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

  return log.Finish(m_isReady);
}

}  // namespace SPF::Data::GameData::Finders
