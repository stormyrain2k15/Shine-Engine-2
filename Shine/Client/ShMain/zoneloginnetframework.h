#pragma once

#include "NetMgr.h"
#include "charselectframework.h"

#include "Common/Bytes.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

enum class ZoneLoginState {
    Disconnected,
    AwaitingSeed,
    AwaitingMapLoginAck,
    MapLoginAccepted,
    MapLoginCompleteSent,
    Failed,
};

class ZoneLoginNetFrameWork {
public:
    using SendSink = Net::SendSink;

    ZoneLoginNetFrameWork(
        const ZoneTransfer& transfer,
        Shine::ByteVector checksum,
        SendSink sendSink);
    ZoneLoginNetFrameWork(
        const ZoneTransfer& transfer,
        Shine::ByteVector checksum,
        std::shared_ptr<Net> zoneNet);

    void OnConnected();
    void ProcessNetMsg(Shine::ByteView bytes);

    [[nodiscard]] const ZoneTransfer& transfer() const noexcept { return transfer_; }
    [[nodiscard]] ZoneLoginState state() const noexcept { return state_; }
    [[nodiscard]] const std::optional<Shine::Protocol::TW2012::MapLoginAck>& mapLogin() const noexcept {
        return mapLogin_;
    }
    [[nodiscard]] std::uint16_t mapLoginError() const noexcept { return mapLoginError_; }
    [[nodiscard]] const std::optional<std::uint8_t>& wrongDataFileIndex() const noexcept {
        return wrongDataFileIndex_;
    }
    [[nodiscard]] const std::shared_ptr<Net>& zoneNet() const noexcept { return zoneNet_; }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    void DispatchFrame(const Shine::Protocol::Frame& frame);
    void On_NC_MISC_SEED_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_MAP_LOGIN_ACK(const Shine::Protocol::Frame& frame);
    void On_NC_MAP_LOGINFAIL_ACK(const Shine::Protocol::Frame& frame);

    bool NcMapLoginReq();
    bool NcMapLoginComplete();
    void Fail(std::string message);

    ZoneTransfer transfer_;
    Shine::ByteVector checksum_;
    std::shared_ptr<Net> zoneNet_;
    ZoneLoginState state_{ZoneLoginState::Disconnected};
    std::optional<Shine::Protocol::TW2012::MapLoginAck> mapLogin_;
    std::uint16_t mapLoginError_{};
    std::optional<std::uint8_t> wrongDataFileIndex_;
    std::string error_;
};
