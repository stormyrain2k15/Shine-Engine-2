#pragma once

#include "Common/Bytes.h"
#include "Common/Result.h"
#include "Protocol/Frame.h"
#include "TW2012/Data/SpawnData.h"
#include "TW2012/Zone/WorldVisibility.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace Shine::TW2012::Zone {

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
