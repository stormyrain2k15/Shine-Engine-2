#pragma once

#include "Common/Bytes.h"
#include "Protocol/Frame.h"

#include <iomanip>
#include <sstream>
#include <string>

namespace Shine::Protocol::TW2012 {
inline std::string FormatTraceHex(ByteView bytes) {
    std::ostringstream text;
    text << std::hex << std::uppercase << std::setfill('0');
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        if (index != 0) text << '-';
        text << std::setw(2) << static_cast<unsigned>(bytes[index]);
    }
    return text.str();
}

inline std::string FormatClientRawTrace(ByteView bytes) {
    return "CLIENT RX raw bytes=" + std::to_string(bytes.size()) +
           " raw=" + (bytes.empty() ? std::string("<empty>") : FormatTraceHex(bytes));
}

inline std::string FormatClientRequestTrace(const Frame& frame) {
    std::ostringstream text;
    text << "CLIENT REQ opcode=0x"
         << std::hex << std::uppercase << std::setfill('0') << std::setw(4)
         << static_cast<unsigned>(frame.opcode)
         << " payload=" << std::dec << frame.payload.size();
    return text.str();
}

inline std::string FormatClientPayloadTrace(const Frame& frame, bool redact) {
    if (redact) return "CLIENT REQ plaintext=<redacted>";
    if (frame.payload.empty()) return "CLIENT REQ plaintext=<empty>";
    return "CLIENT REQ plaintext=" + FormatTraceHex(frame.payload);
}

inline std::string FormatServerTransmitTrace(const Frame& frame, ByteView raw) {
    std::ostringstream text;
    text << "SERVER TX opcode=0x"
         << std::hex << std::uppercase << std::setfill('0') << std::setw(4)
         << static_cast<unsigned>(frame.opcode)
         << " payload=" << std::dec << frame.payload.size()
         << " raw=" << (raw.empty() ? std::string("<empty>") : FormatTraceHex(raw));
    return text.str();
}
}