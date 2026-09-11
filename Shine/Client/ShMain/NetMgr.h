#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "Protocol/TW2012/XorCipher.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Net {
public:
    using SendSink = std::function<void(Shine::ByteView)>;

    explicit Net(SendSink sendSink);

    void ResetStream();
    [[nodiscard]] bool SetXorPosition(std::uint16_t position);
    [[nodiscard]] bool SendFrame(std::uint16_t opcode, Shine::ByteVector payload);
    [[nodiscard]] Shine::Result<std::vector<Shine::Protocol::Frame>> PushIncoming(
        Shine::ByteView bytes);

    [[nodiscard]] bool cipherReady() const noexcept { return txCipher_.has_value(); }
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

private:
    void Fail(std::string message);

    SendSink sendSink_;
    Shine::ByteVector receiveBuffer_;
    std::optional<Shine::Protocol::TW2012::XorCipher> txCipher_;
    std::string error_;
};

class NetMgr {
public:
    [[nodiscard]] bool Init() noexcept;
    void Update(float currentTime) noexcept;
    void Terminate() noexcept;

    void SetWorldMgr(std::shared_ptr<Net> worldMgr) noexcept;
    [[nodiscard]] Net* WorldMgr() const noexcept;
    [[nodiscard]] const std::shared_ptr<Net>& WorldMgrShared() const noexcept;

private:
    bool initialized_{};
    std::shared_ptr<Net> worldMgr_;
};
