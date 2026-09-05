#include "TW2012/Zone/PlayerSession.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/XorCipher.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <stdexcept>

namespace Shine::TW2012::Zone {

PlayerSession::PlayerSession(std::uint16_t seedPosition)
    : seedPosition_(seedPosition) {
    if (seedPosition >= Protocol::TW2012::XorCipher::kTableSize) {
        throw std::out_of_range("TW2012 Zone seed position must be in range 0..498");
    }
}

Result<ByteVector> PlayerSession::Start() {
    using namespace Protocol::TW2012;

    if (inbound_) {
        return Result<ByteVector>::Failure("TW2012 Zone session already started");
    }

    auto seedPayload = EncodeZoneSeedAck(seedPosition_);
    if (!seedPayload.ok()) {
        return Result<ByteVector>::Failure(seedPayload.error());
    }

    auto encodedSeedAck = Protocol::EncodeFrame(
        Protocol::Frame{kSeedAck.wire, std::move(seedPayload).value()});
    if (!encodedSeedAck.ok()) {
        return Result<ByteVector>::Failure(encodedSeedAck.error());
    }

    inbound_.emplace(seedPosition_);
    return Result<ByteVector>::Success(std::move(encodedSeedAck).value());
}

Result<PlayerSessionUpdate> PlayerSession::Push(ByteView bytes) {
    if (!inbound_) {
        return Result<PlayerSessionUpdate>::Failure(
            "TW2012 Zone session must send SEED_ACK before receiving client frames");
    }

    PlayerSessionUpdate update;
    auto frames = inbound_->Push(bytes);
    if (!frames.ok()) {
        return Result<PlayerSessionUpdate>::Failure(frames.error());
    }
    update.frames = std::move(frames).value();
    return Result<PlayerSessionUpdate>::Success(std::move(update));
}

}
