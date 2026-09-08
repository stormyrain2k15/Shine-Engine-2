#include "TW2012/Zone/WorldInteraction.h"

#include "Protocol/TW2012/Opcodes.h"
#include "TW2012/Data/ShnTable.h"
#include "TW2012/Data/WorldText.h"

#include <algorithm>
#include <limits>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace Shine::TW2012::Zone {
namespace {

void WriteU16(ByteVector& output, std::size_t offset, std::uint16_t value) {
    output[offset] = static_cast<Byte>(value & 0xFFU);
    output[offset + 1U] = static_cast<Byte>((value >> 8U) & 0xFFU);
}

void WriteU32(ByteVector& output, std::size_t offset, std::uint32_t value) {
    output[offset] = static_cast<Byte>(value & 0xFFU);
    output[offset + 1U] = static_cast<Byte>((value >> 8U) & 0xFFU);
    output[offset + 2U] = static_cast<Byte>((value >> 16U) & 0xFFU);
    output[offset + 3U] = static_cast<Byte>((value >> 24U) & 0xFFU);
}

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

Result<ByteVector> EncodeFixed(
    std::string_view text,
    std::size_t width,
    std::string_view fieldName) {
    if (text.size() > width) {
        return Result<ByteVector>::Failure(
            "TW2012 " + std::string(fieldName) + " exceeds fixed field width");
    }
    ByteVector output(width, 0U);
    std::copy(text.begin(), text.end(), output.begin());
    return Result<ByteVector>::Success(std::move(output));
}

Result<std::string> LoadScriptString(
    const std::filesystem::path& path,
    std::string_view key) {
    auto document = Data::LoadWorldText(path);
    if (!document.ok()) return Result<std::string>::Failure(document.error());
    const auto* table = document.value().findTable("Script");
    if (!table) return Result<std::string>::Failure(path.string() + " is missing #Table Script");
    const auto keyColumn = table->columnIndex("ScrIndex");
    const auto valueColumn = table->columnIndex("ScrString");
    if (!keyColumn || !valueColumn) {
        return Result<std::string>::Failure(path.string() + " is missing ScrIndex/ScrString");
    }
    for (const auto& row : table->rows) {
        if (*keyColumn >= row.values.size() || *valueColumn >= row.values.size()) continue;
        if (row.values[*keyColumn] == key) {
            return Result<std::string>::Success(row.values[*valueColumn]);
        }
    }
    return Result<std::string>::Failure(
        path.string() + " is missing script key " + std::string(key));
}

Result<std::string> FormatLinkTitle(
    std::string_view format,
    std::string_view displayName) {
    const auto position = format.find("%s");
    if (position == std::string_view::npos) {
        return Result<std::string>::Failure("TW2012 LinkTitle script string is missing %s");
    }
    std::string title;
    title.reserve(format.size() - 2U + displayName.size());
    title.append(format.substr(0U, position));
    title.append(displayName);
    title.append(format.substr(position + 2U));
    return Result<std::string>::Success(std::move(title));
}

bool LevelAllowed(std::uint8_t playerLevel, const Data::NpcLinkDefinition& link) {
    return playerLevel >= link.levelFrom && playerLevel <= link.levelTo;
}

Result<Protocol::Frame> BuildServerMenuFrame(
    std::uint16_t npcHandle,
    std::uint32_t npcX,
    std::uint32_t npcY,
    std::string_view title,
    std::string_view yes,
    std::string_view no) {
    using namespace Protocol::TW2012;

    auto titleBytes = EncodeFixed(title, 128U, "SERVERMENU title");
    if (!titleBytes.ok()) return Result<Protocol::Frame>::Failure(titleBytes.error());
    auto yesBytes = EncodeFixed(yes, 32U, "SERVERMENU item text");
    if (!yesBytes.ok()) return Result<Protocol::Frame>::Failure(yesBytes.error());
    auto noBytes = EncodeFixed(no, 32U, "SERVERMENU item text");
    if (!noBytes.ok()) return Result<Protocol::Frame>::Failure(noBytes.error());

    ByteVector payload;
    payload.reserve(208U);
    payload.insert(payload.end(), titleBytes.value().begin(), titleBytes.value().end());
    payload.push_back(0U); // original portal server-menu priority
    AppendU16(payload, npcHandle);
    AppendU32(payload, npcX);
    AppendU32(payload, npcY);
    AppendU16(payload, 1000U);
    payload.push_back(2U);
    payload.push_back(0U); // first registered callback: Link
    payload.insert(payload.end(), yesBytes.value().begin(), yesBytes.value().end());
    payload.push_back(1U); // second registered callback: Cancel
    payload.insert(payload.end(), noBytes.value().begin(), noBytes.value().end());
    return Result<Protocol::Frame>::Success(
        Protocol::Frame{kMenuServerMenuRequest.wire, std::move(payload)});
}

Result<Protocol::Frame> BuildMultiLinkFrame(
    std::uint16_t npcHandle,
    std::uint32_t npcX,
    std::uint32_t npcY,
    std::span<const GateLinkCandidate> destinations) {
    using namespace Protocol::TW2012;

    if (destinations.empty() || destinations.size() > 5U) {
        return Result<Protocol::Frame>::Failure(
            "TW2012 MULTY_LINK_CMD requires one to five destinations");
    }
    ByteVector payload;
    payload.reserve(73U);
    AppendU16(payload, npcHandle);
    AppendU32(payload, npcX);
    AppendU32(payload, npcY);
    AppendU16(payload, 1000U);
    payload.push_back(static_cast<Byte>(destinations.size()));
    for (std::size_t index = 0; index < 5U; ++index) {
        if (index >= destinations.size()) {
            payload.insert(payload.end(), 12U, 0U);
            continue;
        }
        auto name = EncodeFixed(destinations[index].link.mapClient, 12U, "MULTY_LINK Name3");
        if (!name.ok()) return Result<Protocol::Frame>::Failure(name.error());
        payload.insert(payload.end(), name.value().begin(), name.value().end());
    }
    return Result<Protocol::Frame>::Success(
        Protocol::Frame{kMapMultiLink.wire, std::move(payload)});
}

Protocol::Frame BuildErrorFrame(std::uint16_t opcode, std::uint16_t error) {
    ByteVector payload;
    payload.reserve(2U);
    AppendU16(payload, error);
    return Protocol::Frame{opcode, std::move(payload)};
}

}

Result<GateMapCatalog> GateMapCatalog::Load(const std::filesystem::path& path) {
    auto table = Data::LoadShnTable(path);
    if (!table.ok()) return Result<GateMapCatalog>::Failure(table.error());

    std::vector<GateMapInfo> records;
    records.reserve(table.value().rows().size());
    for (std::size_t row = 0; row < table.value().rows().size(); ++row) {
        auto id = table.value().unsignedAt(row, "ID");
        auto mapName = table.value().stringAt(row, "MapName");
        auto displayName = table.value().stringAt(row, "Name");
        auto regenX = table.value().unsignedAt(row, "RegenX");
        auto regenY = table.value().unsignedAt(row, "RegenY");
        if (!id.ok() || !mapName.ok() || !displayName.ok() || !regenX.ok() || !regenY.ok()) {
            return Result<GateMapCatalog>::Failure(
                "MapInfo.shn row " + std::to_string(row) +
                " missing ID/MapName/Name/RegenX/RegenY");
        }
        if (id.value() > std::numeric_limits<std::uint16_t>::max()) {
            return Result<GateMapCatalog>::Failure(
                "MapInfo.shn row " + std::to_string(row) + " ID exceeds uint16");
        }
        if (regenX.value() > std::numeric_limits<std::uint32_t>::max() ||
            regenY.value() > std::numeric_limits<std::uint32_t>::max()) {
            return Result<GateMapCatalog>::Failure(
                "MapInfo.shn row " + std::to_string(row) + " coordinate exceeds uint32");
        }
        records.push_back(GateMapInfo{
            static_cast<std::uint16_t>(id.value()),
            std::string(mapName.value()),
            std::string(displayName.value()),
            static_cast<std::uint32_t>(regenX.value()),
            static_cast<std::uint32_t>(regenY.value()),
        });
    }
    return BuildForTesting(std::move(records));
}

Result<GateMapCatalog> GateMapCatalog::BuildForTesting(std::vector<GateMapInfo> records) {
    GateMapCatalog catalog;
    catalog.byName_.reserve(records.size());
    std::unordered_set<std::uint16_t> ids;
    ids.reserve(records.size());

    for (auto& record : records) {
        if (record.mapName.empty()) {
            return Result<GateMapCatalog>::Failure("MapInfo contains an empty MapName");
        }
        if (!ids.insert(record.id).second) {
            return Result<GateMapCatalog>::Failure(
                "MapInfo contains duplicate ID: " + std::to_string(record.id));
        }
        const auto mapName = record.mapName;
        if (!catalog.byName_.emplace(mapName, std::move(record)).second) {
            return Result<GateMapCatalog>::Failure(
                "MapInfo contains duplicate MapName: " + mapName);
        }
    }
    return Result<GateMapCatalog>::Success(std::move(catalog));
}

const GateMapInfo* GateMapCatalog::find(std::string_view mapName) const noexcept {
    const auto found = byName_.find(std::string(mapName));
    return found == byName_.end() ? nullptr : &found->second;
}

Result<std::uint16_t> ParseWorldObjectHandle(ByteView payload) {
    if (payload.size() != 2U) {
        return Result<std::uint16_t>::Failure(
            "world object interaction payload must contain exactly one uint16 handle");
    }
    return Result<std::uint16_t>::Success(
        static_cast<std::uint16_t>(payload[0]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(payload[1]) << 8U));
}

const VisibleWorldEntity* FindVisibleWorldEntity(
    std::span<const VisibleWorldEntity> entities,
    std::uint16_t handle) noexcept {
    const auto found = std::find_if(
        entities.begin(), entities.end(),
        [handle](const VisibleWorldEntity& entity) { return entity.handle == handle; });
    return found == entities.end() ? nullptr : &*found;
}

Result<Protocol::Frame> BuildTargetInfoFrame(const VisibleWorldEntity& entity) {
    using namespace Protocol::TW2012;

    if (entity.handle == 0U || entity.handle == 0xFFFFU) {
        return Result<Protocol::Frame>::Failure("target info requires a valid world object handle");
    }

    // Exact CN2012 TargetObject::to_SendInform emits 24 bytes total:
    // 2-byte opcode + 22-byte payload. The four DWORDs are the object's
    // current/max HP and current/max SP values. Newly presented entities start
    // at their source-defined maxima. The remaining byte and trailing WORD are
    // intentionally neutral until their exact TW2012 semantics are proven.
    ByteVector payload(22U, 0U);
    payload[0] = 0U;
    WriteU16(payload, 1U, entity.handle);
    WriteU32(payload, 3U, entity.spawn.maxHp);
    WriteU32(payload, 7U, entity.spawn.maxHp);
    WriteU32(payload, 11U, entity.spawn.maxSp);
    WriteU32(payload, 15U, entity.spawn.maxSp);
    payload[19U] = 0U;
    WriteU16(payload, 20U, 0U);

    return Result<Protocol::Frame>::Success(
        Protocol::Frame{kBattleTargetInfo.wire, std::move(payload)});
}

Protocol::Frame BuildNpcMenuOpenFrame(std::uint16_t handle) {
    using namespace Protocol::TW2012;
    ByteVector payload(2U, 0U);
    WriteU16(payload, 0U, handle);
    return Protocol::Frame{kNpcMenuOpen.wire, std::move(payload)};
}

Result<GateUiStrings> LoadGateUiStrings(const std::filesystem::path& heroRoot) {
    auto title = LoadScriptString(heroRoot / "Script" / "MenuString.txt", "LinkTitle");
    if (!title.ok()) return Result<GateUiStrings>::Failure(title.error());
    auto yes = LoadScriptString(heroRoot / "Script" / "ETC.txt", "Yes");
    if (!yes.ok()) return Result<GateUiStrings>::Failure(yes.error());
    auto no = LoadScriptString(heroRoot / "Script" / "ETC.txt", "No");
    if (!no.ok()) return Result<GateUiStrings>::Failure(no.error());
    return Result<GateUiStrings>::Success(GateUiStrings{
        std::move(title).value(), std::move(yes).value(), std::move(no).value()});
}

Result<GatePrompt> BuildGatePrompt(
    std::uint16_t npcHandle,
    std::uint32_t npcX,
    std::uint32_t npcY,
    std::uint8_t playerLevel,
    std::span<const GateLinkCandidate> links,
    const GateMapCatalog& mapInfo,
    const GateUiStrings& strings) {
    if (npcHandle == 0U || npcHandle == 0xFFFFU) {
        return Result<GatePrompt>::Failure("TW2012 Gate prompt requires a valid NPC handle");
    }

    std::vector<GateLinkCandidate> eligible;
    for (const auto& destination : links) {
        if (!destination.sameZone) continue;
        if (!LevelAllowed(playerLevel, destination.link)) continue;
        if (!mapInfo.find(destination.link.mapClient)) continue;
        // LinkTable::Party is not a generic instance/party classifier. Retail
        // Roumen ordinary Gate rows carry Party=1; role/family selects the
        // instance/expedition path separately.
        eligible.push_back(destination);
    }
    if (eligible.empty()) {
        return Result<GatePrompt>::Failure("TW2012 Gate has no eligible same-zone destinations");
    }

    if (eligible.size() == 1U) {
        const auto* map = mapInfo.find(eligible.front().link.mapClient);
        if (!map) return Result<GatePrompt>::Failure("TW2012 Gate destination is missing MapInfo");
        auto title = FormatLinkTitle(strings.linkTitleTemplate, map->displayName);
        if (!title.ok()) return Result<GatePrompt>::Failure(title.error());
        auto frame = BuildServerMenuFrame(
            npcHandle, npcX, npcY, title.value(), strings.yes, strings.no);
        if (!frame.ok()) return Result<GatePrompt>::Failure(frame.error());
        return Result<GatePrompt>::Success(GatePrompt{
            GatePromptKind::SingleConfirm,
            npcHandle,
            std::move(eligible),
            std::move(frame).value(),
        });
    }

    auto frame = BuildMultiLinkFrame(npcHandle, npcX, npcY, eligible);
    if (!frame.ok()) return Result<GatePrompt>::Failure(frame.error());
    return Result<GatePrompt>::Success(GatePrompt{
        GatePromptKind::MultiSelect,
        npcHandle,
        std::move(eligible),
        std::move(frame).value(),
    });
}

Result<Protocol::Frame> BuildGateLinkSameFrame(
    const GateLinkCandidate& destination,
    const GateMapCatalog& mapInfo) {
    using namespace Protocol::TW2012;

    if (!destination.sameZone) {
        return Result<Protocol::Frame>::Failure(
            "TW2012 Gate destination is not owned by the current Zone");
    }
    const auto* map = mapInfo.find(destination.link.mapClient);
    if (!map) {
        return Result<Protocol::Frame>::Failure(
            "TW2012 Gate destination is missing MapInfo: " + destination.link.mapClient);
    }

    ByteVector payload;
    payload.reserve(10U);
    AppendU16(payload, map->id);
    AppendU32(payload, destination.link.x);
    AppendU32(payload, destination.link.y);
    return Result<Protocol::Frame>::Success(
        Protocol::Frame{kMapLinkSame.wire, std::move(payload)});
}

Result<std::optional<GateLinkCandidate>> ResolveGateServerMenuAck(
    const GatePrompt& prompt,
    ByteView payload) {
    if (prompt.kind != GatePromptKind::SingleConfirm || prompt.destinations.size() != 1U) {
        return Result<std::optional<GateLinkCandidate>>::Failure(
            "TW2012 SERVERMENU_ACK does not match a single-link Gate prompt");
    }
    if (payload.size() != 1U) {
        return Result<std::optional<GateLinkCandidate>>::Failure(
            "TW2012 SERVERMENU_ACK payload must be exactly one byte");
    }
    if (payload.front() == 0U) {
        return Result<std::optional<GateLinkCandidate>>::Success(prompt.destinations.front());
    }
    if (payload.front() == 1U) {
        return Result<std::optional<GateLinkCandidate>>::Success(std::nullopt);
    }
    return Result<std::optional<GateLinkCandidate>>::Failure(
        "TW2012 SERVERMENU_ACK reply is outside Gate callback range");
}

Result<GateMultiSelectionResult> ResolveGateMultiLinkSelection(
    const GatePrompt& prompt,
    ByteView payload) {
    using namespace Protocol::TW2012;

    if (prompt.kind != GatePromptKind::MultiSelect) {
        return Result<GateMultiSelectionResult>::Failure(
            "TW2012 MULTY_LINK_SELECT_REQ does not match a multi-link Gate prompt");
    }
    if (payload.size() != 12U) {
        return Result<GateMultiSelectionResult>::Failure(
            "TW2012 MULTY_LINK_SELECT_REQ payload must be exactly 12 bytes");
    }
    const auto end = std::find(payload.begin(), payload.end(), static_cast<Byte>(0U));
    const std::string selected(
        reinterpret_cast<const char*>(payload.data()),
        static_cast<std::size_t>(end - payload.begin()));
    const auto found = std::find_if(
        prompt.destinations.begin(), prompt.destinations.end(),
        [&](const GateLinkCandidate& destination) {
            return destination.link.mapClient == selected;
        });
    if (found == prompt.destinations.end()) {
        return Result<GateMultiSelectionResult>::Success(GateMultiSelectionResult{
            BuildErrorFrame(kMapMultiLinkSelectAck.wire, 0x202DU),
            std::nullopt,
        });
    }
    return Result<GateMultiSelectionResult>::Success(GateMultiSelectionResult{
        BuildErrorFrame(kMapMultiLinkSelectAck.wire, 0x2028U),
        *found,
    });
}

Result<bool> ValidateMapLoginComplete(ByteView payload) {
    if (payload.size() != 32U) {
        return Result<bool>::Failure(
            "TW2012 MAP_LOGINCOMPLETE_CMD payload must be exactly 32 bytes for same-zone link");
    }
    return Result<bool>::Success(true);
}

}
