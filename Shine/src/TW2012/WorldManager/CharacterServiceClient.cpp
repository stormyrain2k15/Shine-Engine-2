#include "TW2012/WorldManager/CharacterServiceClient.h"

#include "Net/TcpClient.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/CharacterDataPackets.h"
#include "Protocol/TW2012/S2SPackets.h"
#include "TW2012/WorldManager/CharacterServiceHandshake.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <thread>

namespace Shine::TW2012::WorldManager {

CharacterServiceClient::CharacterServiceClient(
    const Config& config,
    DiagnosticSink diagnostics)
    : config_(config), diagnostics_(std::move(diagnostics)) {}

Result<ByteVector> CharacterServiceClient::List(
    std::uint16_t sessionHandle,
    std::uint32_t accountId) {
    using namespace Protocol::TW2012;

    if (accountId == 0) {
        return Result<ByteVector>::Failure("Character avatar-list account id must be nonzero");
    }

    std::scoped_lock requestLock(requestMutex_);
    std::shared_ptr<Net::TcpConnection> connection;
    {
        std::unique_lock stateLock(stateMutex_);
        const bool becameReady = responseCv_.wait_for(
            stateLock,
            std::chrono::seconds(5),
            [&]() { return ready_.load() && static_cast<bool>(connection_); });
        if (!becameReady) {
            return Result<ByteVector>::Failure("Character service is not ready");
        }

        connection = connection_;
        ClearPendingLocked();
        pendingSession_ = sessionHandle;
        pendingExpectedOpcode_ = kUserAvatarInfoAck.wire;
    }

    auto encoded = Protocol::EncodeFrame(Protocol::Frame{
        kUserAvatarListRequest.wire,
        EncodeAvatarListRequest(AvatarListRequest{
            .sessionHandle = sessionHandle,
            .accountId = accountId,
        }),
    });
    if (!encoded.ok()) {
        FailPending("Character avatar-list request encode failed: " + encoded.error());
        return Result<ByteVector>::Failure(encoded.error());
    }

    {
        std::scoped_lock sendLock(sendMutex_);
        connection->Send(encoded.value());
    }
    if (!connection->IsOpen()) {
        FailPending("Character service disconnected while sending avatar-list request");
    } else {
        Log("AVATAR_LIST_REQ sent session=" + std::to_string(sessionHandle) +
            " account=" + std::to_string(accountId));
    }

    ByteVector responsePayload;
    std::uint16_t responseOpcode = 0;
    {
        std::unique_lock stateLock(stateMutex_);
        const bool completed = responseCv_.wait_for(
            stateLock,
            std::chrono::seconds(5),
            [&]() {
                return pendingResponse_.has_value() ||
                       !pendingError_.empty() ||
                       !ready_.load();
            });
        if (!completed) {
            ClearPendingLocked();
            return Result<ByteVector>::Failure("Character avatar-list request timed out");
        }
        if (!pendingError_.empty()) {
            const auto error = pendingError_;
            ClearPendingLocked();
            return Result<ByteVector>::Failure(error);
        }
        if (!pendingResponse_.has_value() || !pendingResponseOpcode_.has_value()) {
            ClearPendingLocked();
            return Result<ByteVector>::Failure("Character service disconnected before avatar-list response");
        }

        responsePayload = std::move(*pendingResponse_);
        responseOpcode = *pendingResponseOpcode_;
        ClearPendingLocked();
    }

    if (responseOpcode != kUserAvatarInfoAck.wire) {
        return Result<ByteVector>::Failure("Character avatar-list response opcode mismatch");
    }
    auto info = ValidateAvatarInfoResponse(responsePayload);
    if (!info.ok()) return Result<ByteVector>::Failure(info.error());
    if (info.value().sessionHandle != sessionHandle) {
        return Result<ByteVector>::Failure("Character avatar-list response session handle mismatch");
    }
    if (info.value().backendFailure) {
        return Result<ByteVector>::Failure("Character service reported avatar-list backend failure");
    }

    return Result<ByteVector>::Success(std::move(responsePayload));
}

Result<Protocol::Frame> CharacterServiceClient::Create(
    std::uint16_t sessionHandle,
    std::uint32_t accountId,
    std::uint8_t createWorld,
    std::uint8_t adminLevel,
    const Protocol::TW2012::AvatarCreateRequest& request) {
    using namespace Protocol::TW2012;

    if (accountId == 0) {
        return Result<Protocol::Frame>::Failure("Character create account id must be nonzero");
    }

    auto requestPayload = EncodeAvatarCreateDataRequest(AvatarCreateDataRequest{
        .sessionHandle = sessionHandle,
        .accountId = accountId,
        .createWorld = createWorld,
        .adminLevel = adminLevel,
        .clientData = request,
    });
    if (!requestPayload.ok()) {
        return Result<Protocol::Frame>::Failure(requestPayload.error());
    }

    std::scoped_lock requestLock(requestMutex_);
    std::shared_ptr<Net::TcpConnection> connection;
    {
        std::unique_lock stateLock(stateMutex_);
        const bool becameReady = responseCv_.wait_for(
            stateLock,
            std::chrono::seconds(5),
            [&]() { return ready_.load() && static_cast<bool>(connection_); });
        if (!becameReady) {
            return Result<Protocol::Frame>::Failure("Character service is not ready");
        }

        connection = connection_;
        ClearPendingLocked();
        pendingSession_ = sessionHandle;
        pendingExpectedOpcode_ = kAvatarCreateDataFailAck.wire;
        pendingAlternateOpcode_ = kAvatarCreateDataSuccessAck.wire;
    }

    auto encoded = Protocol::EncodeFrame(Protocol::Frame{
        kAvatarCreateDataRequest.wire,
        std::move(requestPayload).value(),
    });
    if (!encoded.ok()) {
        FailPending("Character create request encode failed: " + encoded.error());
        return Result<Protocol::Frame>::Failure(encoded.error());
    }

    {
        std::scoped_lock sendLock(sendMutex_);
        connection->Send(encoded.value());
    }
    if (!connection->IsOpen()) {
        FailPending("Character service disconnected while sending create request");
    } else {
        Log("AVATAR_CREATE_DATA_REQ sent session=" + std::to_string(sessionHandle) +
            " account=" + std::to_string(accountId) +
            " name=" + request.name);
    }

    Protocol::Frame response;
    {
        std::unique_lock stateLock(stateMutex_);
        const bool completed = responseCv_.wait_for(
            stateLock,
            std::chrono::seconds(5),
            [&]() {
                return pendingResponse_.has_value() ||
                       !pendingError_.empty() ||
                       !ready_.load();
            });
        if (!completed) {
            ClearPendingLocked();
            return Result<Protocol::Frame>::Failure("Character create request timed out");
        }
        if (!pendingError_.empty()) {
            const auto error = pendingError_;
            ClearPendingLocked();
            return Result<Protocol::Frame>::Failure(error);
        }
        if (!pendingResponse_.has_value() || !pendingResponseOpcode_.has_value()) {
            ClearPendingLocked();
            return Result<Protocol::Frame>::Failure("Character service disconnected before create response");
        }

        response.opcode = *pendingResponseOpcode_;
        response.payload = std::move(*pendingResponse_);
        ClearPendingLocked();
    }

    if (response.opcode == kAvatarCreateDataFailAck.wire) {
        auto failure = DecodeAvatarCreateDataFailure(response.payload);
        if (!failure.ok()) return Result<Protocol::Frame>::Failure(failure.error());
        if (failure.value().sessionHandle != sessionHandle) {
            return Result<Protocol::Frame>::Failure("Character create failure session handle mismatch");
        }
        if (failure.value().name != request.name) {
            return Result<Protocol::Frame>::Failure("Character create failure name mismatch");
        }
        return Result<Protocol::Frame>::Success(std::move(response));
    }

    if (response.opcode == kAvatarCreateDataSuccessAck.wire) {
        auto success = ValidateAvatarCreateDataSuccess(response.payload);
        if (!success.ok()) return Result<Protocol::Frame>::Failure(success.error());
        if (success.value().sessionHandle != sessionHandle) {
            return Result<Protocol::Frame>::Failure("Character create success session handle mismatch");
        }
        return Result<Protocol::Frame>::Success(std::move(response));
    }

    return Result<Protocol::Frame>::Failure("Character create response opcode mismatch");
}

Result<Protocol::TW2012::CharacterStateData> CharacterServiceClient::LoadState(
    std::uint16_t sessionHandle,
    std::int32_t charNo) {
    using namespace Protocol::TW2012;

    if (charNo <= 0) {
        return Result<CharacterStateData>::Failure("Character state charNo must be positive");
    }

    std::scoped_lock requestLock(requestMutex_);
    std::shared_ptr<Net::TcpConnection> connection;
    {
        std::unique_lock stateLock(stateMutex_);
        const bool becameReady = responseCv_.wait_for(
            stateLock,
            std::chrono::seconds(5),
            [&]() { return ready_.load() && static_cast<bool>(connection_); });
        if (!becameReady) {
            return Result<CharacterStateData>::Failure("Character service is not ready");
        }

        connection = connection_;
        ClearPendingLocked();
        pendingCharacterStateSession_ = sessionHandle;
    }

    auto encoded = Protocol::EncodeFrame(Protocol::Frame{
        kCharacterDataRequest.wire,
        EncodeCharacterDataRequest(CharacterDataRequest{
            .sessionHandle = sessionHandle,
            .charNo = charNo,
        }),
    });
    if (!encoded.ok()) {
        FailPending("Character CHARDATA_REQ encode failed: " + encoded.error());
        return Result<CharacterStateData>::Failure(encoded.error());
    }

    {
        std::scoped_lock sendLock(sendMutex_);
        connection->Send(encoded.value());
    }
    if (!connection->IsOpen()) {
        FailPending("Character service disconnected while sending CHARDATA_REQ");
    } else {
        Log("NC_CHAR_CHARDATA_REQ 0x1004 sent session=" +
            std::to_string(sessionHandle) + " charNo=" + std::to_string(charNo));
    }

    CharacterStateData state;
    {
        std::unique_lock stateLock(stateMutex_);
        const bool completed = responseCv_.wait_for(
            stateLock,
            std::chrono::seconds(5),
            [&]() {
                return (pendingCharacterBase_.has_value() &&
                        pendingCharacterShape_.has_value() &&
                        pendingCharacterStateAck_) ||
                       !pendingError_.empty() ||
                       !ready_.load();
            });
        if (!completed) {
            ClearPendingLocked();
            return Result<CharacterStateData>::Failure("Character CHARDATA_REQ timed out");
        }
        if (!pendingError_.empty()) {
            const auto error = pendingError_;
            ClearPendingLocked();
            return Result<CharacterStateData>::Failure(error);
        }
        if (!pendingCharacterBase_.has_value() ||
            !pendingCharacterShape_.has_value() ||
            !pendingCharacterStateAck_) {
            ClearPendingLocked();
            return Result<CharacterStateData>::Failure(
                "Character CHARDATA transaction ended before BASE/SHAPE/ACK");
        }
        state.base = *pendingCharacterBase_;
        state.shape = *pendingCharacterShape_;
        ClearPendingLocked();
    }

    return Result<CharacterStateData>::Success(state);
}

void CharacterServiceClient::Run() {
    using namespace Protocol::TW2012;

    for (;;) {
        ready_.store(false);
        auto connected = Net::ConnectTcp(config_.characterHost, config_.characterPort);
        if (!connected.ok()) {
            Log("Character service connect failed: " + connected.error());
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }

        std::shared_ptr<Net::TcpConnection> connection(std::move(connected).value());
        {
            std::scoped_lock stateLock(stateMutex_);
            connection_ = connection;
            pendingError_.clear();
        }
        Log("Character service connected " + config_.characterHost + ':' +
            std::to_string(config_.characterPort));

        CharacterServiceHandshake handshake(config_.worldId);
        ByteVector pending;
        std::array<Byte, 4096> receiveBuffer{};

        while (connection->IsOpen()) {
            auto received = connection->Receive(receiveBuffer);
            if (!received.ok()) {
                Log("Character service receive failed: " + received.error());
                break;
            }
            if (received.value() == 0) break;

            pending.insert(
                pending.end(),
                receiveBuffer.begin(),
                receiveBuffer.begin() + static_cast<std::ptrdiff_t>(received.value()));

            bool protocolFailed = false;
            for (;;) {
                const auto probe = Protocol::ProbeFrame(pending);
                if (probe.status == Protocol::FrameProbeStatus::NeedMore) break;
                if (probe.status == Protocol::FrameProbeStatus::Invalid) {
                    Log("Character S2S frame rejected: " + probe.error);
                    protocolFailed = true;
                    break;
                }

                ByteVector rawFrame(
                    pending.begin(),
                    pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
                pending.erase(
                    pending.begin(),
                    pending.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

                auto frame = Protocol::DecodeFrame(rawFrame);
                if (!frame.ok()) {
                    Log("Character S2S frame decode failed: " + frame.error());
                    protocolFailed = true;
                    break;
                }

                if (handshake.ready() &&
                    (frame.value().opcode == kCharacterDataBaseCommand.wire ||
                     frame.value().opcode == kCharacterDataShapeCommand.wire ||
                     frame.value().opcode == kCharacterDataAck.wire)) {
                    std::uint16_t responseSession = 0;
                    std::optional<CharacterBaseData> base;
                    std::optional<CharacterShapeData> shape;
                    bool finalAck = false;

                    if (frame.value().opcode == kCharacterDataBaseCommand.wire) {
                        auto decoded = DecodeCharacterDataBaseResponse(frame.value().payload);
                        if (!decoded.ok()) {
                            Log("Character NC_CHAR_BASE_CMD rejected: " + decoded.error());
                            protocolFailed = true;
                            break;
                        }
                        responseSession = decoded.value().sessionHandle;
                        base = decoded.value().base;
                    } else if (frame.value().opcode == kCharacterDataShapeCommand.wire) {
                        auto decoded = DecodeCharacterDataShapeResponse(frame.value().payload);
                        if (!decoded.ok()) {
                            Log("Character NC_CHAR_SHAPE_CMD rejected: " + decoded.error());
                            protocolFailed = true;
                            break;
                        }
                        responseSession = decoded.value().sessionHandle;
                        shape = decoded.value().shape;
                    } else {
                        auto decoded = DecodeCharacterDataAck(frame.value().payload);
                        if (!decoded.ok()) {
                            Log("Character NC_CHAR_CHARDATA_ACK rejected: " + decoded.error());
                            protocolFailed = true;
                            break;
                        }
                        responseSession = decoded.value();
                        finalAck = true;
                    }

                    bool delivered = false;
                    {
                        std::scoped_lock stateLock(stateMutex_);
                        if (pendingCharacterStateSession_.has_value() &&
                            *pendingCharacterStateSession_ == responseSession) {
                            if (base.has_value() && !pendingCharacterBase_.has_value()) {
                                pendingCharacterBase_ = *base;
                                delivered = true;
                            } else if (shape.has_value() && !pendingCharacterShape_.has_value()) {
                                pendingCharacterShape_ = *shape;
                                delivered = true;
                            } else if (finalAck && !pendingCharacterStateAck_) {
                                pendingCharacterStateAck_ = true;
                                delivered = true;
                            }
                        }
                    }
                    if (delivered) {
                        responseCv_.notify_all();
                        if (base.has_value()) {
                            Log("NC_CHAR_BASE_CMD 0x1007 received session=" +
                                std::to_string(responseSession));
                        } else if (shape.has_value()) {
                            Log("NC_CHAR_SHAPE_CMD 0x1008 received session=" +
                                std::to_string(responseSession));
                        } else {
                            Log("NC_CHAR_CHARDATA_ACK 0x1005 received session=" +
                                std::to_string(responseSession));
                        }
                    } else {
                        Log("unexpected/duplicate Character CHARDATA response session=" +
                            std::to_string(responseSession) + " opcode=" +
                            std::to_string(frame.value().opcode));
                    }
                    continue;
                }

                if (handshake.ready() &&
                    (frame.value().opcode == kUserAvatarInfoAck.wire ||
                     frame.value().opcode == kAvatarCreateDataFailAck.wire ||
                     frame.value().opcode == kAvatarCreateDataSuccessAck.wire)) {
                    std::uint16_t responseSession = 0;
                    std::string responseDescription;

                    if (frame.value().opcode == kUserAvatarInfoAck.wire) {
                        auto info = ValidateAvatarInfoResponse(frame.value().payload);
                        if (!info.ok()) {
                            Log("Character AVATARINFO_ACK rejected: " + info.error());
                            protocolFailed = true;
                            break;
                        }
                        responseSession = info.value().sessionHandle;
                        responseDescription = info.value().backendFailure
                            ? "AVATARINFO_ACK backend_failure"
                            : "AVATARINFO_ACK avatars=" + std::to_string(info.value().avatarCount);
                    } else if (frame.value().opcode == kAvatarCreateDataFailAck.wire) {
                        auto failure = DecodeAvatarCreateDataFailure(frame.value().payload);
                        if (!failure.ok()) {
                            Log("Character AVATAR_CREATE_DATA_FAIL_ACK rejected: " + failure.error());
                            protocolFailed = true;
                            break;
                        }
                        responseSession = failure.value().sessionHandle;
                        responseDescription = "AVATAR_CREATE_DATA_FAIL_ACK name=" +
                            failure.value().name + " error=" + std::to_string(failure.value().error);
                    } else {
                        auto success = ValidateAvatarCreateDataSuccess(frame.value().payload);
                        if (!success.ok()) {
                            Log("Character AVATAR_CREATE_DATA_SUC_ACK rejected: " + success.error());
                            protocolFailed = true;
                            break;
                        }
                        responseSession = success.value().sessionHandle;
                        responseDescription = "AVATAR_CREATE_DATA_SUC_ACK";
                    }

                    bool delivered = false;
                    {
                        std::scoped_lock stateLock(stateMutex_);
                        const bool expectedOpcode =
                            (pendingExpectedOpcode_.has_value() &&
                             *pendingExpectedOpcode_ == frame.value().opcode) ||
                            (pendingAlternateOpcode_.has_value() &&
                             *pendingAlternateOpcode_ == frame.value().opcode);
                        if (pendingSession_.has_value() &&
                            *pendingSession_ == responseSession &&
                            expectedOpcode &&
                            !pendingResponse_.has_value()) {
                            pendingResponseOpcode_ = frame.value().opcode;
                            pendingResponse_ = frame.value().payload;
                            delivered = true;
                        }
                    }

                    if (delivered) {
                        responseCv_.notify_all();
                        Log(responseDescription + " received session=" +
                            std::to_string(responseSession));
                    } else {
                        Log("unexpected Character response opcode=" +
                            std::to_string(frame.value().opcode) +
                            " session=" + std::to_string(responseSession));
                    }
                    continue;
                }

                const bool wasReady = handshake.ready();
                auto response = handshake.OnFrame(frame.value());
                if (!response.ok()) {
                    Log("Character S2S protocol rejected: " + response.error());
                    protocolFailed = true;
                    break;
                }

                if (!wasReady && frame.value().opcode == kS2SConnectionReady.wire) {
                    Log("Character S2S RDY received");
                }

                if (response.value().has_value()) {
                    auto encodedResponse = Protocol::EncodeFrame(*response.value());
                    if (!encodedResponse.ok()) {
                        Log("Character S2S response encode failed: " + encodedResponse.error());
                        protocolFailed = true;
                        break;
                    }
                    {
                        std::scoped_lock sendLock(sendMutex_);
                        connection->Send(encodedResponse.value());
                    }
                    if (!connection->IsOpen()) {
                        protocolFailed = true;
                        break;
                    }

                    if (response.value()->opcode == kS2SConnectionRequest.wire) {
                        Log("Character S2S REQ sent");
                    } else if (response.value()->opcode == kS2SHeartbeatAck.wire) {
                        Log("Character S2S HEARTBEAT_ACK sent");
                    }
                } else if (frame.value().opcode == kS2SHeartbeatAck.wire) {
                    Log("Character S2S HEARTBEAT_ACK received");
                }

                if (!wasReady && handshake.ready()) {
                    ready_.store(true);
                    responseCv_.notify_all();
                    Log("Character S2S ready");
                }
            }

            if (protocolFailed) {
                connection->Close();
                break;
            }
        }

        ready_.store(false);
        {
            std::scoped_lock stateLock(stateMutex_);
            if (connection_ == connection) connection_.reset();
            if ((pendingSession_.has_value() || pendingCharacterStateSession_.has_value()) &&
                pendingError_.empty()) {
                pendingError_ = "Character service disconnected";
            }
        }
        responseCv_.notify_all();
        Log("Character service disconnected; retrying");
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

void CharacterServiceClient::FailPending(const std::string& error) {
    {
        std::scoped_lock stateLock(stateMutex_);
        if (pendingSession_.has_value() || pendingCharacterStateSession_.has_value()) {
            pendingError_ = error;
        }
    }
    responseCv_.notify_all();
}

void CharacterServiceClient::ClearPendingLocked() {
    pendingSession_.reset();
    pendingExpectedOpcode_.reset();
    pendingAlternateOpcode_.reset();
    pendingResponseOpcode_.reset();
    pendingResponse_.reset();
    pendingCharacterStateSession_.reset();
    pendingCharacterBase_.reset();
    pendingCharacterShape_.reset();
    pendingCharacterStateAck_ = false;
    pendingError_.clear();
}

void CharacterServiceClient::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}

}
