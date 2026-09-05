#include "Protocol/TW2012/S2SCaptureTrace.h"

#include <iomanip>
#include <sstream>

namespace Shine::Protocol::TW2012 {
namespace {

std::string Hex(ByteView bytes) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i != 0) out << '-';
        out << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return out.str();
}

std::string Opcode(std::uint16_t opcode) {
    std::ostringstream out;
    out << std::hex << std::uppercase << std::setw(4) << std::setfill('0')
        << static_cast<unsigned>(opcode);
    return out.str();
}

}

std::string FormatS2SRawChunkTrace(
    std::string_view channel,
    std::uint64_t connectionId,
    ByteView raw) {
    return std::string(channel) + " conn=" + std::to_string(connectionId) +
        " RX chunk bytes=" + std::to_string(raw.size()) +
        " raw=" + Hex(raw);
}

std::string FormatS2SFrameTrace(
    std::string_view channel,
    std::uint64_t connectionId,
    const Frame& frame,
    ByteView rawFrame) {
    return std::string(channel) + " conn=" + std::to_string(connectionId) +
        " RX frame opcode=0x" + Opcode(frame.opcode) +
        " payload=" + std::to_string(frame.payload.size()) +
        " raw=" + Hex(rawFrame) +
        " plaintext=" + (frame.payload.empty() ? std::string("<empty>") : Hex(frame.payload));
}

}
