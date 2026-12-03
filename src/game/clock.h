#pragma once

#include <cstdint>

#pragma pack(push, 1)
namespace jc::Base
{
class CClock
{
  public:
    static CClock* Get()
    {
        return *(CClock**)0x142ED0E78;
    }

  public:
    char _pad[0x2C];
    bool m_paused;
};
}; // namespace jc::Base
#pragma pack(pop)

namespace jc
{
inline bool IsGameplayActive()
{
    // The state used by the original console for active gameplay.
    constexpr uint32_t playing = 15;
    if (*(const uint32_t*)0x142D6F8AC != playing) {
        return false;
    }

    const auto clock = Base::CClock::Get();
    return clock && !clock->m_paused;
}
} // namespace jc
