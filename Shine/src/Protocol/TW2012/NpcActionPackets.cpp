#include "Protocol/TW2012/NpcActionPackets.h"

#include "Protocol/TW2012/Opcodes.h"

namespace Shine::Protocol::TW2012 {
namespace {

void AppendU16(ByteVector& output, std::uint16_t value) {
    output.push_back(static_cast<Byte>(value & 0xFFU));
    output.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
}

void AppendU32(ByteVector& output, std::uint32_t value) {
    output.push_back(static_cast<Byte>(value & 0xFFU));
    output.push_back(static_cast<Byte>((value >> 8U) & 0xFFU));
    output.push_back(static_cast<Byte>((value >> 16U) & 0xFFU));
    output.push_back(static_cast<Byte>((value >> 24U) & 0xFFU));
}

}

ByteVector EncodeNpcActionCommand(const NpcActionCommand& command) {
    ByteVector output;
    output.reserve(7U);
    output.push_back(command.type);
    AppendU16(output, command.npcHandle);
    AppendU32(output, command.eCode);
    return output;
}

Frame BuildNpcActionFrame(const NpcActionCommand& command) {
    return Frame{kNpcActionCommand.wire, EncodeNpcActionCommand(command)};
}

}
