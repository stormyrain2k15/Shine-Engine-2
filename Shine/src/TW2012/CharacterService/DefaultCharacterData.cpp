#include "TW2012/CharacterService/DefaultCharacterData.h"

namespace Shine::TW2012::CharacterService {

std::optional<DefaultCharacterData> DefaultCharacterDataForClass(
    std::uint8_t classId) {
    DefaultCharacterData data{
        .loginZone = "RouN",
        .x = 5979,
        .y = 5276,
        .hp = 999,
        .sp = 999,
        .hpStones = 0,
        .spStones = 0,
        .money = 0,
    };

    switch (classId) {
        case 1:
            data.hpStones = 15;
            data.spStones = 7;
            return data;
        case 6:
            data.hpStones = 14;
            data.spStones = 10;
            return data;
        case 11:
            data.hpStones = 13;
            data.spStones = 10;
            return data;
        case 16:
        case 21:
            data.hpStones = 11;
            data.spStones = 15;
            return data;
        default:
            return std::nullopt;
    }
}

}
