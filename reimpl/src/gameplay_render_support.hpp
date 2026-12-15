#pragma once

#include "stellar7/gameplay.hpp"

namespace stellar7 {
// The playable and Level 5 ordinals include the current main pass. Both
// ordinary display and gate entry read 12C8 before the tail increments it.
inline std::uint16_t campaignSightTick(std::uint16_t ordinal, std::size_t level, bool playable) noexcept {
    return playable || level == 4 ? static_cast<std::uint16_t>(ordinal - 1) : ordinal;
}

int wrap(int value, int modulus);
int signedAngle(std::int32_t angle);
int arithmeticShiftRightSix(int value);
bool isHostile(const Level1Entity& entity);
const Level1Entity* primaryHostile(const GameplayModel& model);
bool isLevel3Phase(GameplayPhase phase) noexcept;
bool isPlayableCampaignPhase(GameplayPhase phase) noexcept;
bool isLevel2Phase(GameplayPhase phase) noexcept;
bool isCampaignGameplayPhase(GameplayPhase phase) noexcept;
} // namespace stellar7
