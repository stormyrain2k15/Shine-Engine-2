#pragma once

#include "Protocol/Ara2016/WorldHandoffPackets.h"
#include "Protocol/Shine2005/LoginPackets.h"
#include "Protocol/TAW2009/LoginPackets.h"
#include "Protocol/TW2012/LoginPackets.h"

#include <array>
#include <cstdint>
#include <map>
#include <mutex>
#include <optional>

namespace Shine::TW2012::WorldManager {

class TransferRegistry {
public:
    void SetBK2006CompactEnabled(bool enabled) noexcept;
    void SetTAW2009CompactEnabled(bool enabled) noexcept;
    bool Add(const Protocol::TW2012::WillLoginRequest& request);
    bool Add(const Protocol::Ara2016::WillLoginRequest& request);
    [[nodiscard]] std::optional<std::uint32_t> Find(
        const Protocol::TW2012::LoginWorldRequest& request) const;
    [[nodiscard]] std::optional<std::uint32_t> Consume(
        const Protocol::TW2012::LoginWorldRequest& request);
    [[nodiscard]] std::optional<std::uint32_t> Consume(
        const Protocol::TAW2009::LoginWorldRequest& request);
    [[nodiscard]] std::optional<std::uint32_t> Consume(
        const Protocol::Shine2005::LoginWorldRequest& request);
    [[nodiscard]] std::optional<std::uint32_t> Consume(
        const Protocol::Ara2016::LoginWorldRequest& request);
    [[nodiscard]] std::size_t size() const;

private:
    static bool Matches(
        const Protocol::TW2012::WillLoginRequest& stored,
        const Protocol::TW2012::LoginWorldRequest& request) noexcept;
    static bool MatchesBK2006Compact(
        const Protocol::TW2012::WillLoginRequest& stored,
        const Protocol::TW2012::LoginWorldRequest& request) noexcept;
    static bool MatchesTAW2009Compact(
        const Protocol::TW2012::WillLoginRequest& stored,
        const Protocol::TW2012::LoginWorldRequest& request) noexcept;
    static bool MatchesTAW2009(
        const Protocol::TW2012::WillLoginRequest& stored,
        const Protocol::TAW2009::LoginWorldRequest& request) noexcept;
    static bool MatchesShine2005(
        const Protocol::TW2012::WillLoginRequest& stored,
        const Protocol::Shine2005::LoginWorldRequest& request) noexcept;
    static bool MatchesAra2016(
        const Protocol::Ara2016::WillLoginRequest& stored,
        const Protocol::Ara2016::LoginWorldRequest& request) noexcept;

    mutable std::mutex mutex_;
    bool bk2006CompactEnabled_{};
    bool taw2009CompactEnabled_{};
    std::array<
        std::optional<Protocol::TW2012::WillLoginRequest>,
        Protocol::TW2012::kWorldTransferSlotCount> transfers_{};
    std::map<std::uint16_t, Protocol::Ara2016::WillLoginRequest> araTransfers_;
};

}
