#pragma once

#include <cstdint>

namespace Shine::TW2012::CharacterService::CharacterStateSql {

// p_Char_GetAllData result-set ordinals recovered from the original 2012
// Character service. Keep these positional: the legacy service reads the
// stored-procedure row by ordinal rather than by column name.
inline constexpr std::uint16_t kAuxiliary = 1;
inline constexpr std::uint16_t kSlot = 2;
inline constexpr std::uint16_t kCharacterId = 3;
inline constexpr std::uint16_t kLevel = 4;
inline constexpr std::uint16_t kExperience = 5;
inline constexpr std::uint16_t kCurrentHp = 6;
inline constexpr std::uint16_t kCurrentSp = 7;
inline constexpr std::uint16_t kLegacyField = 8;
inline constexpr std::uint16_t kHpStone = 9;
inline constexpr std::uint16_t kSpStone = 10;
inline constexpr std::uint16_t kPowerStone = 11;
inline constexpr std::uint16_t kGuardStone = 12;
inline constexpr std::uint16_t kCen = 13;
inline constexpr std::uint16_t kFame = 14;
inline constexpr std::uint16_t kFlags = 15;
inline constexpr std::uint16_t kAdminLevel = 16;
inline constexpr std::uint16_t kCurrentMap = 17;
inline constexpr std::uint16_t kX = 18;
inline constexpr std::uint16_t kY = 19;
inline constexpr std::uint16_t kDirection = 20;
inline constexpr std::uint16_t kPrisonMinutes = 21;
inline constexpr std::uint16_t kPkCount = 22;
inline constexpr std::uint16_t kPkYellowTime = 23;
inline constexpr std::uint16_t kStrength = 24;
inline constexpr std::uint16_t kConstitute = 25;
inline constexpr std::uint16_t kDexterity = 26;
inline constexpr std::uint16_t kIntelligence = 27;
inline constexpr std::uint16_t kMentalPower = 28;
inline constexpr std::uint16_t kRedistributePoint = 29;
inline constexpr std::uint16_t kColumnCount = 29;

} // namespace Shine::TW2012::CharacterService::CharacterStateSql
