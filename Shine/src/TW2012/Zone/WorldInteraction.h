#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "TW2012/Data/ShnTable.h"
#include "TW2012/Data/SpawnData.h"
#include "TW2012/Zone/WorldVisibility.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Shine::TW2012::Zone {

enum class PvpFieldType : std::uint8_t {
    PK_NO_MAP = 0,
    NORMAL_MAP = 1,
    MY_PARTY_NORMAL_MAP = 2,
    FIELD_GUILD_MAP = 3,
    MY_GUILD_NORMAL_MAP = 4,
    MY_SERVER_NORMAL_MAP = 5,
    GUILD_MAP = 6,
    FIELD_MAP = 7,
};

inline constexpr std::size_t kPvpFieldTypeCount = 8U;
inline constexpr std::uint16_t kPvpPkModeToggleRequestWire = 0x10C7U;
inline constexpr std::uint16_t kPvpPkModeToggleAckWire = 0x10C8U;
inline constexpr std::uint16_t kPvpPkModeToggleCommandWire = 0x10C9U;
inline constexpr std::uint16_t kPvpFieldStatusWire = 0x181EU;

struct PvpPolicy {
    PvpFieldType fieldType{PvpFieldType::PK_NO_MAP};
    std::uint32_t pkMode{};
    std::uint8_t minLevel{};
    std::uint8_t party{};
    std::uint8_t guild{};
    std::uint8_t academy{};
    std::uint8_t corps{};
    std::uint8_t wedding{};
    std::uint8_t holyPromise{};
    std::uint8_t friendRelation{};
};

struct PvpIdentify {
    std::int32_t friendRelation{};
    std::int32_t wedding{};
    std::int32_t holyPromise{};
    std::int32_t academy{};
    std::int32_t party{};
    std::int32_t sameGuild{};
    std::int32_t corps{};
    std::uint8_t attackerLevel{};
    std::uint8_t defenderLevel{};
    std::int32_t isInGuildWar{};
    std::int32_t enemyGuild{};
    std::int32_t enemyDisposition{};
    std::int32_t pkMode{};
};

class PvpPolicyCatalog {
public:
    [[nodiscard]] static Result<PvpPolicyCatalog> Load(
        const std::filesystem::path& mapInfoPath,
        const std::filesystem::path& pvpNoAttackPath) {
        auto policies = Data::LoadShnTable(pvpNoAttackPath);
        if (!policies.ok()) return Result<PvpPolicyCatalog>::Failure(policies.error());
        auto maps = Data::LoadShnTable(mapInfoPath);
        if (!maps.ok()) return Result<PvpPolicyCatalog>::Failure(maps.error());

        std::vector<PvpPolicy> decodedPolicies;
        decodedPolicies.reserve(policies.value().rows().size());
        for (std::size_t row = 0; row < policies.value().rows().size(); ++row) {
            auto field = policies.value().unsignedAt(row, "PKN_Field");
            auto pk = policies.value().unsignedAt(row, "PKN_PK");
            auto minLevel = policies.value().unsignedAt(row, "PKN_MinLV");
            auto party = policies.value().unsignedAt(row, "PKN_Party");
            auto guild = policies.value().unsignedAt(row, "PKN_Guild");
            auto academy = policies.value().unsignedAt(row, "PKN_Academy");
            auto corps = policies.value().unsignedAt(row, "PKN_Corps");
            auto wedding = policies.value().unsignedAt(row, "PKN_Wedding");
            auto holy = policies.value().unsignedAt(row, "PKN_Holy");
            auto friendRelation = policies.value().unsignedAt(row, "PKN_Friend");
            if (!field.ok() || !pk.ok() || !minLevel.ok() || !party.ok() || !guild.ok() ||
                !academy.ok() || !corps.ok() || !wedding.ok() || !holy.ok() ||
                !friendRelation.ok()) {
                return Result<PvpPolicyCatalog>::Failure(
                    "PVPNoAttack.shn row " + std::to_string(row) + " is missing a required PvP column");
            }
            if (field.value() >= kPvpFieldTypeCount || pk.value() > 4U ||
                minLevel.value() > std::numeric_limits<std::uint8_t>::max() ||
                party.value() > 1U || guild.value() > 1U || academy.value() > 1U ||
                corps.value() > 1U || wedding.value() > 1U || holy.value() > 1U ||
                friendRelation.value() > 1U) {
                return Result<PvpPolicyCatalog>::Failure(
                    "PVPNoAttack.shn row " + std::to_string(row) + " contains an out-of-range PvP value");
            }
            decodedPolicies.push_back(PvpPolicy{
                static_cast<PvpFieldType>(field.value()),
                static_cast<std::uint32_t>(pk.value()),
                static_cast<std::uint8_t>(minLevel.value()),
                static_cast<std::uint8_t>(party.value()),
                static_cast<std::uint8_t>(guild.value()),
                static_cast<std::uint8_t>(academy.value()),
                static_cast<std::uint8_t>(corps.value()),
                static_cast<std::uint8_t>(wedding.value()),
                static_cast<std::uint8_t>(holy.value()),
                static_cast<std::uint8_t>(friendRelation.value()),
            });
        }

        std::unordered_map<std::string, PvpFieldType> configuredByMap;
        configuredByMap.reserve(maps.value().rows().size());
        for (std::size_t row = 0; row < maps.value().rows().size(); ++row) {
            auto mapName = maps.value().stringAt(row, "MapName");
            auto field = maps.value().unsignedAt(row, "PKN_Field");
            if (!mapName.ok() || !field.ok()) {
                return Result<PvpPolicyCatalog>::Failure(
                    "MapInfo.shn row " + std::to_string(row) + " is missing MapName/PKN_Field");
            }
            if (field.value() >= kPvpFieldTypeCount) {
                return Result<PvpPolicyCatalog>::Failure(
                    "MapInfo.shn row " + std::to_string(row) + " has invalid PKN_Field");
            }
            if (!configuredByMap.emplace(
                    std::string(mapName.value()), static_cast<PvpFieldType>(field.value())).second) {
                return Result<PvpPolicyCatalog>::Failure(
                    "MapInfo.shn contains duplicate MapName: " + std::string(mapName.value()));
            }
        }
        return BuildForTesting(std::move(decodedPolicies), std::move(configuredByMap));
    }

    [[nodiscard]] static Result<PvpPolicyCatalog> BuildForTesting(
        std::vector<PvpPolicy> policies,
        std::unordered_map<std::string, PvpFieldType> configuredByMap) {
        PvpPolicyCatalog catalog;
        std::array<bool, kPvpFieldTypeCount> seen{};
        for (const auto& policy : policies) {
            const auto index = static_cast<std::size_t>(policy.fieldType);
            if (index >= kPvpFieldTypeCount || policy.pkMode > 4U || policy.party > 1U ||
                policy.guild > 1U || policy.academy > 1U || policy.corps > 1U ||
                policy.wedding > 1U || policy.holyPromise > 1U || policy.friendRelation > 1U) {
                return Result<PvpPolicyCatalog>::Failure("PvP policy contains an invalid value");
            }
            if (seen[index]) {
                return Result<PvpPolicyCatalog>::Failure(
                    "PvP policy contains duplicate PKN_Field " + std::to_string(index));
            }
            seen[index] = true;
            catalog.policies_[index] = policy;
        }
        for (std::size_t index = 0; index < kPvpFieldTypeCount; ++index) {
            if (!seen[index]) {
                return Result<PvpPolicyCatalog>::Failure(
                    "PvP policy is missing PKN_Field " + std::to_string(index));
            }
        }
        for (const auto& [mapName, fieldType] : configuredByMap) {
            if (mapName.empty()) {
                return Result<PvpPolicyCatalog>::Failure("PvP map policy contains an empty MapName");
            }
            if (static_cast<std::size_t>(fieldType) >= kPvpFieldTypeCount) {
                return Result<PvpPolicyCatalog>::Failure(
                    "PvP map policy contains invalid PKN_Field for " + mapName);
            }
        }
        catalog.configuredByMap_ = std::move(configuredByMap);
        return Result<PvpPolicyCatalog>::Success(std::move(catalog));
    }

    [[nodiscard]] const PvpPolicy* policy(PvpFieldType fieldType) const noexcept {
        const auto index = static_cast<std::size_t>(fieldType);
        return index < kPvpFieldTypeCount ? &policies_[index] : nullptr;
    }

    [[nodiscard]] std::optional<PvpFieldType> configuredFieldType(
        std::string_view mapName) const noexcept {
        const auto found = configuredByMap_.find(std::string(mapName));
        if (found == configuredByMap_.end()) return std::nullopt;
        return found->second;
    }

    [[nodiscard]] const PvpPolicy* configuredPolicy(std::string_view mapName) const noexcept {
        const auto fieldType = configuredFieldType(mapName);
        return fieldType ? policy(*fieldType) : nullptr;
    }

    [[nodiscard]] std::size_t mapCount() const noexcept { return configuredByMap_.size(); }

private:
    std::array<PvpPolicy, kPvpFieldTypeCount> policies_{};
    std::unordered_map<std::string, PvpFieldType> configuredByMap_;
};

struct PvpFieldState {
    PvpFieldType configuredFieldType{PvpFieldType::PK_NO_MAP};
    PvpFieldType currentFieldType{PvpFieldType::PK_NO_MAP};
};

struct PvpFieldTransition {
    bool accepted{};
    std::uint8_t status{};
};

enum class PkModeToggleResult : std::uint16_t {
    Success = 0x2040U,
    BlockedByState = 0x2041U,
    FieldNotToggleable = 0x2042U,
};

struct PkModeToggleOutcome {
    bool isPkMode{};
    PkModeToggleResult result{PkModeToggleResult::Success};
};

[[nodiscard]] inline bool IsPkToggleField(const PvpPolicy* policy) noexcept {
    return policy != nullptr && (policy->pkMode == 3U || policy->pkMode == 4U);
}

[[nodiscard]] inline bool CanPvpAttack(
    const PvpIdentify& identify,
    const PvpPolicy* policy) noexcept {
    if (!policy) return false;
    if (policy->minLevel > identify.attackerLevel || policy->minLevel > identify.defenderLevel) {
        return false;
    }
    if (policy->party == 1U && identify.party == 1) return false;
    if (policy->guild == 1U && identify.sameGuild == 1) return false;
    if (policy->academy == 1U && identify.academy == 1) return false;
    if (policy->corps == 1U && identify.corps == 1) return false;
    if (policy->wedding == 1U && identify.wedding == 1) return false;
    if (policy->holyPromise == 1U && identify.holyPromise == 1) return false;
    if (policy->friendRelation == 1U && identify.friendRelation == 1) return false;

    switch (policy->pkMode) {
    case 0U:
        return false;
    case 1U:
        return true;
    case 2U:
        return identify.isInGuildWar != 0 && identify.enemyGuild == 1;
    case 3U:
        return identify.pkMode == 1 || identify.enemyDisposition == 1;
    case 4U:
        if (identify.isInGuildWar == 1) {
            if (identify.enemyGuild == 1) return true;
            if (identify.sameGuild == 1) return false;
        }
        return identify.pkMode == 1 || identify.enemyDisposition == 1;
    default:
        return false;
    }
}

[[nodiscard]] inline Result<PvpFieldState> BuildPvpFieldState(
    const PvpPolicyCatalog& catalog,
    std::string_view mapName) {
    const auto configured = catalog.configuredFieldType(mapName);
    if (!configured) {
        return Result<PvpFieldState>::Failure(
            "MapInfo.shn has no PvP policy for map " + std::string(mapName));
    }
    return Result<PvpFieldState>::Success(PvpFieldState{*configured, *configured});
}

[[nodiscard]] inline bool SetCurrentPvpFieldType(
    PvpFieldState& state,
    std::uint32_t rawFieldType) noexcept {
    if (rawFieldType >= kPvpFieldTypeCount) return false;
    state.currentFieldType = static_cast<PvpFieldType>(rawFieldType);
    return true;
}

[[nodiscard]] inline PvpFieldTransition SetPvpFieldTypeFromScript(
    PvpFieldState& state,
    std::uint32_t rawFieldType) noexcept {
    const bool accepted = SetCurrentPvpFieldType(state, rawFieldType);
    return PvpFieldTransition{accepted, 1U};
}

[[nodiscard]] inline std::uint8_t PvpBattleStart(PvpFieldState& state) noexcept {
    state.currentFieldType = state.configuredFieldType;
    return static_cast<std::uint8_t>(state.currentFieldType);
}

[[nodiscard]] inline std::uint8_t PvpBattleStop(PvpFieldState& state) noexcept {
    state.currentFieldType = PvpFieldType::PK_NO_MAP;
    return 0U;
}

[[nodiscard]] inline PkModeToggleOutcome ResolvePkModeToggle(
    const PvpPolicy* currentPolicy,
    bool currentPkMode,
    bool stateAllowsToggle) noexcept {
    if (currentPolicy && !IsPkToggleField(currentPolicy)) {
        return PkModeToggleOutcome{false, PkModeToggleResult::FieldNotToggleable};
    }
    if (!stateAllowsToggle) {
        return PkModeToggleOutcome{currentPkMode, PkModeToggleResult::BlockedByState};
    }
    return PkModeToggleOutcome{!currentPkMode, PkModeToggleResult::Success};
}

[[nodiscard]] inline PkModeToggleOutcome ResolvePkModeCommand(
    const PvpPolicy* currentPolicy,
    bool requestedPkMode) noexcept {
    if (currentPolicy && !IsPkToggleField(currentPolicy) && requestedPkMode) {
        return PkModeToggleOutcome{false, PkModeToggleResult::FieldNotToggleable};
    }
    return PkModeToggleOutcome{requestedPkMode, PkModeToggleResult::Success};
}

[[nodiscard]] inline Protocol::Frame BuildPkModeToggleAckFrame(
    const PkModeToggleOutcome& outcome) {
    const auto result = static_cast<std::uint16_t>(outcome.result);
    ByteVector payload{
        static_cast<Byte>(outcome.isPkMode ? 1U : 0U),
        static_cast<Byte>(result & 0xFFU),
        static_cast<Byte>((result >> 8U) & 0xFFU),
    };
    return Protocol::Frame{kPvpPkModeToggleAckWire, std::move(payload)};
}

[[nodiscard]] inline Protocol::Frame BuildPvpFieldStatusFrame(std::uint8_t status) {
    return Protocol::Frame{kPvpFieldStatusWire, ByteVector{status}};
}

struct GateMapInfo {
    std::uint16_t id{};
    std::string mapName;
    std::string displayName;
    std::uint32_t regenX{};
    std::uint32_t regenY{};
};

class GateMapCatalog {
public:
    [[nodiscard]] static Result<GateMapCatalog> Load(const std::filesystem::path& path);
    [[nodiscard]] static Result<GateMapCatalog> BuildForTesting(std::vector<GateMapInfo> records);

    [[nodiscard]] const GateMapInfo* find(std::string_view mapName) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept { return byName_.size(); }

private:
    std::unordered_map<std::string, GateMapInfo> byName_;
};

struct GateLinkCandidate {
    Data::NpcLinkDefinition link;
    bool sameZone{};
};

struct GateUiStrings {
    std::string linkTitleTemplate;
    std::string yes;
    std::string no;
};

enum class GatePromptKind : std::uint8_t {
    SingleConfirm,
    MultiSelect,
};

struct GatePrompt {
    GatePromptKind kind{GatePromptKind::SingleConfirm};
    std::uint16_t npcHandle{};
    std::vector<GateLinkCandidate> destinations;
    Protocol::Frame frame;
};

struct GateMultiSelectionResult {
    Protocol::Frame ack;
    std::optional<GateLinkCandidate> destination;
};

[[nodiscard]] Result<std::uint16_t> ParseWorldObjectHandle(ByteView payload);

[[nodiscard]] const VisibleWorldEntity* FindVisibleWorldEntity(
    std::span<const VisibleWorldEntity> entities,
    std::uint16_t handle) noexcept;

[[nodiscard]] Result<Protocol::Frame> BuildTargetInfoFrame(
    const VisibleWorldEntity& entity);

[[nodiscard]] Protocol::Frame BuildNpcMenuOpenFrame(std::uint16_t handle);

[[nodiscard]] Result<GateUiStrings> LoadGateUiStrings(const std::filesystem::path& heroRoot);

[[nodiscard]] Result<GatePrompt> BuildGatePrompt(
    std::uint16_t npcHandle,
    std::uint32_t npcX,
    std::uint32_t npcY,
    std::uint8_t playerLevel,
    std::span<const GateLinkCandidate> links,
    const GateMapCatalog& mapInfo,
    const GateUiStrings& strings);

[[nodiscard]] Result<Protocol::Frame> BuildGateLinkSameFrame(
    const GateLinkCandidate& destination,
    const GateMapCatalog& mapInfo);

[[nodiscard]] Result<std::optional<GateLinkCandidate>> ResolveGateServerMenuAck(
    const GatePrompt& prompt,
    ByteView payload);

[[nodiscard]] Result<GateMultiSelectionResult> ResolveGateMultiLinkSelection(
    const GatePrompt& prompt,
    ByteView payload);

[[nodiscard]] Result<bool> ValidateMapLoginComplete(ByteView payload);

}
