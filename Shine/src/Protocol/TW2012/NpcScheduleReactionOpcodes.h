#pragma once

#include "Protocol/TW2012/Opcodes.h"

namespace Shine::Protocol::TW2012 {

inline constexpr OpcodeDef kNpcActionCommand        = Define(0x0872); // wire 0x2072
inline constexpr OpcodeDef kEventNpcStandStartZone  = Define(0x026A); // wire 0x086A
inline constexpr OpcodeDef kEventNpcStandEndZone    = Define(0x026B); // wire 0x086B
inline constexpr OpcodeDef kEventNpcStandStartClient = Define(0x026C); // wire 0x086C
inline constexpr OpcodeDef kEventNpcStandEndClient   = Define(0x026D); // wire 0x086D

}
