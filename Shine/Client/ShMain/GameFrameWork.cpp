#include "GameFrameWork.h"

#include "Protocol/TW2012/Opcodes.h"

#include <cstddef>
#include <optional>
#include <utility>

using namespace Shine::Protocol::TW2012;

namespace {

std::uint16_t ReadU16(Shine::ByteView bytes, std::size_t offset) {
    return static_cast<std::uint16_t>(bytes[offset]) |
        static_cast<std::uint16_t>(static_cast<std::uint16_t>(bytes[offset + 1U]) << 8U);
}

std::uint32_t ReadU32(Shine::ByteView bytes, std::size_t offset) {
    return static_cast<std::uint32_t>(bytes[offset]) |
        (static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U) |
        (static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U) |
        (static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U);
}

AbStateInformation ReadAbStateInformation(Shine::ByteView bytes, std::size_t offset) {
    return AbStateInformation{
        ReadU32(bytes, offset),
        ReadU32(bytes, offset + 4U),
        ReadU32(bytes, offset + 8U),
    };
}

std::optional<NpcShopKind> ShopKindForOpcode(std::uint16_t opcode) {
    if (opcode == kMenuShopTableWeapon.wire) return NpcShopKind::Weapon;
    if (opcode == kMenuShopTableSkill.wire) return NpcShopKind::Skill;
    if (opcode == kMenuShopTableItem.wire) return NpcShopKind::Item;
    return std::nullopt;
}

} // namespace

GameFrameWork::GameFrameWork(
    std::shared_ptr<Net> zoneNet,
    std::shared_ptr<Net> worldMgrNet,
    Shine::Protocol::TW2012::MapLoginAck mapLogin)
    : GameFrameWork(
          std::move(zoneNet),
          std::move(worldMgrNet),
          std::move(mapLogin),
          {}) {}

GameFrameWork::GameFrameWork(
    std::shared_ptr<Net> zoneNet,
    std::shared_ptr<Net> worldMgrNet,
    Shine::Protocol::TW2012::MapLoginAck mapLogin,
    std::vector<Shine::Protocol::Frame> deferredWorldFrames)
    : m_spZoneNet(std::move(zoneNet)),
      m_spWorldMgrNet(std::move(worldMgrNet)),
      mapLogin_(std::move(mapLogin)),
      worldMgrFrames_(std::move(deferredWorldFrames)) {
    if (!m_spZoneNet || !m_spWorldMgrNet) {
        Fail("GameFrameWork requires both Zone and WorldManager Net objects");
    }
}

void GameFrameWork::ProcessZoneNetMsg(Shine::ByteView bytes) {
    if (state_ == GameFrameWorkState::Failed) return;
    if (!m_spZoneNet) {
        Fail("GameFrameWork lost its Zone Net");
        return;
    }

    auto frames = m_spZoneNet->PushIncoming(bytes);
    if (!frames.ok()) {
        Fail(frames.error());
        return;
    }

    for (auto& frame : frames.value()) {
        HandleZoneFrame(frame);
        if (state_ == GameFrameWorkState::Failed) return;
        zoneFrames_.push_back(std::move(frame));
    }
}

void GameFrameWork::HandleZoneFrame(const Shine::Protocol::Frame& frame) {
    if (frame.opcode == kBriefInfoMob.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.empty()) {
            Fail("TW2012 0x1C09 world-population payload must include mob count");
            return;
        }

        const std::size_t count = payload[0];
        const std::size_t expectedSize = 1U + count * kBriefInfoRegenMobSize;
        if (payload.size() != expectedSize) {
            Fail("TW2012 0x1C09 world-population payload size does not match mob count");
            return;
        }

        std::vector<BriefInfoRegenMob> decoded;
        decoded.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            const std::size_t base = 1U + index * kBriefInfoRegenMobSize;
            BriefInfoRegenMob mob;
            mob.handle = ReadU16(payload, base);
            mob.mode = payload[base + 2U];
            mob.mobId = ReadU16(payload, base + 3U);
            mob.x = ReadU32(payload, base + 5U);
            mob.y = ReadU32(payload, base + 9U);
            mob.direction = payload[base + 13U];
            mob.flagState = payload[base + 14U];
            for (std::size_t i = 0; i < mob.flag.size(); ++i) {
                mob.flag[i] = payload[base + 15U + i];
            }
            for (std::size_t i = 0; i < mob.animation.size(); ++i) {
                mob.animation[i] = payload[base + 91U + i];
            }
            decoded.push_back(std::move(mob));
        }

        for (auto& mob : decoded) {
            visibleMobs_.push_back(std::move(mob));
        }
        return;
    }

    if (frame.opcode == kSomeoneChangeMode.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 3U) {
            Fail("TW2012 0x2009 change-mode payload must be exactly 3 bytes");
            return;
        }

        modeUpdates_.push_back(ClientModeUpdate{
            ReadU16(payload, 0U),
            payload[2U],
        });
        return;
    }

    if (frame.opcode == kSomeoneStop.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 10U) {
            Fail("TW2012 0x2013 stop payload must be exactly 10 bytes");
            return;
        }

        stopUpdates_.push_back(ClientStopUpdate{
            ReadU16(payload, 0U),
            ReadU32(payload, 2U),
            ReadU32(payload, 6U),
        });
        return;
    }

    if (frame.opcode == kSomeoneMoveWalk.wire || frame.opcode == kSomeoneMoveRun.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 21U) {
            Fail("TW2012 0x2018/0x201A movement payload must be exactly 21 bytes");
            return;
        }

        movementUpdates_.push_back(ClientMovementUpdate{
            frame.opcode == kSomeoneMoveWalk.wire
                ? ClientMovementKind::Walk
                : ClientMovementKind::Run,
            ReadU16(payload, 0U),
            ReadU32(payload, 2U),
            ReadU32(payload, 6U),
            ReadU32(payload, 10U),
            ReadU32(payload, 14U),
            ReadU16(payload, 18U),
            payload[20U],
        });
        return;
    }

    if (frame.opcode == kBattleTargetInfo.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 22U) {
            Fail("TW2012 0x2402 target-info payload must be exactly 22 bytes");
            return;
        }

        ClientTargetInfo target;
        target.unknown0 = payload[0];
        target.handle = ReadU16(payload, 1U);
        target.currentHp = ReadU32(payload, 3U);
        target.maxHp = ReadU32(payload, 7U);
        target.currentSp = ReadU32(payload, 11U);
        target.maxSp = ReadU32(payload, 15U);
        target.unknown19 = payload[19U];
        target.unknown20 = ReadU16(payload, 20U);
        targetInfo_ = target;
        return;
    }

    if (frame.opcode == kNpcMenuOpen.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 2U) {
            Fail("TW2012 0x201C NPC menu-open payload must be exactly one uint16 handle");
            return;
        }
        const auto handle = ReadU16(payload, 0U);
        if (handle == 0U || handle == 0xFFFFU) {
            Fail("TW2012 0x201C NPC menu-open contains an invalid handle");
            return;
        }
        npcMenuHandle_ = handle;
        if (!m_spZoneNet->SendFrame(kNpcMenuOpenAck.wire, Shine::ByteVector{1U})) {
            Fail(m_spZoneNet->error());
        }
        return;
    }

    if (const auto kind = ShopKindForOpcode(frame.opcode)) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() < 4U) {
            Fail("TW2012 NPC shop table payload must include count and NPC handle");
            return;
        }
        const std::size_t count = ReadU16(payload, 0U);
        const auto handle = ReadU16(payload, 2U);
        if (count > 1000U) {
            Fail("TW2012 NPC shop table count exceeds retail capacity");
            return;
        }
        if (handle == 0U || handle == 0xFFFFU) {
            Fail("TW2012 NPC shop table contains an invalid NPC handle");
            return;
        }
        const std::size_t expectedSize = 4U + count * 3U;
        if (payload.size() != expectedSize) {
            Fail("TW2012 NPC shop table payload size does not match item count");
            return;
        }

        ClientNpcShopTable table;
        table.kind = *kind;
        table.npcHandle = handle;
        table.entries.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            const std::size_t base = 4U + index * 3U;
            table.entries.push_back(NpcShopMenuEntry{
                payload[base],
                ReadU16(payload, base + 1U),
            });
        }
        npcShopTables_.push_back(std::move(table));
        return;
    }

    if (frame.opcode == kMenuOpenStorage.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 13U) {
            Fail("TW2012 0x3C08 storage-open payload must be exactly 13 bytes");
            return;
        }
        ClientStorageOpenPage page;
        page.page = payload[9U];
        for (std::size_t i = 0; i < page.raw.size(); ++i) {
            page.raw[i] = payload[i];
        }
        storageOpenPages_.push_back(page);
        return;
    }

    if (frame.opcode == kBriefInfoAbStateChange.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 14U) {
            Fail("TW2012 0x1C18 ABSTATE change payload must be exactly 14 bytes");
            return;
        }
        abStateUpdates_.push_back(ClientAbStateUpdate{
            ReadU16(payload, 0U),
            ReadAbStateInformation(payload, 2U),
        });
        return;
    }

    if (frame.opcode == kBriefInfoAbStateChangeList.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() < 3U) {
            Fail("TW2012 0x1C19 ABSTATE list payload must include handle and count");
            return;
        }
        const auto handle = ReadU16(payload, 0U);
        const std::size_t count = payload[2U];
        const std::size_t expectedSize = 3U + count * 12U;
        if (payload.size() != expectedSize) {
            Fail("TW2012 0x1C19 ABSTATE list payload size does not match count");
            return;
        }
        for (std::size_t index = 0; index < count; ++index) {
            abStateUpdates_.push_back(ClientAbStateUpdate{
                handle,
                ReadAbStateInformation(payload, 3U + index * 12U),
            });
        }
        return;
    }

    if (frame.opcode == kBattleAbStateSet.wire || frame.opcode == kBattleAbStateReset.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 6U) {
            Fail("TW2012 0x2427/0x2428 battle ABSTATE payload must be exactly 6 bytes");
            return;
        }
        battleAbStateChanges_.push_back(ClientBattleAbStateChange{
            frame.opcode == kBattleAbStateSet.wire
                ? ClientBattleAbStateChangeKind::Set
                : ClientBattleAbStateChangeKind::Reset,
            ReadU16(payload, 0U),
            ReadU32(payload, 2U),
        });
        return;
    }

    if (frame.opcode == kBattleAbStateInform.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 8U) {
            Fail("TW2012 0x2429 battle ABSTATE inform payload must be exactly 8 bytes");
            return;
        }
        battleAbStateInforms_.push_back(ClientBattleAbStateInform{
            ReadU32(payload, 0U),
            ReadU32(payload, 4U),
        });
        return;
    }

    if (frame.opcode == kBattleSkillCastSuccessAck.wire) {
        if (!frame.payload.empty()) {
            Fail("TW2012 0x2435 skill-cast-success ACK payload must be empty");
            return;
        }
        ++skillCastSuccessCount_;
        return;
    }

    if (frame.opcode == kBattleSkillObjectHitStart.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 6U) {
            Fail("TW2012 0x244E object hit-start payload must be exactly 6 bytes");
            return;
        }
        skillObjectHitStarts_.push_back(ClientSkillObjectHitStart{
            ReadU16(payload, 0U),
            ReadU16(payload, 2U),
            ReadU16(payload, 4U),
        });
        return;
    }

    if (frame.opcode == kBattleSkillFieldHitStart.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 12U) {
            Fail("TW2012 0x2450 field hit-start payload must be exactly 12 bytes");
            return;
        }
        skillFieldHitStarts_.push_back(ClientSkillFieldHitStart{
            ReadU16(payload, 0U),
            ReadU32(payload, 2U),
            ReadU32(payload, 6U),
            ReadU16(payload, 10U),
        });
        return;
    }

    if (frame.opcode == kBattleSkillHitDamage.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() < 5U) {
            Fail("TW2012 0x2452 skill-damage payload must include index, caster, and target count");
            return;
        }

        constexpr std::size_t targetSize = 14U;
        const std::size_t count = payload[4U];
        const std::size_t expectedSize = 5U + count * targetSize;
        if (payload.size() != expectedSize) {
            Fail("TW2012 0x2452 skill-damage payload size does not match target count");
            return;
        }

        ClientSkillDamageEvent event;
        event.index = ReadU16(payload, 0U);
        event.casterHandle = ReadU16(payload, 2U);
        event.targets.reserve(count);
        for (std::size_t targetIndex = 0; targetIndex < count; ++targetIndex) {
            const std::size_t base = 5U + targetIndex * targetSize;
            ClientSkillDamageTarget target;
            target.handle = ReadU16(payload, base);
            target.flags[0] = payload[base + 2U];
            target.flags[1] = payload[base + 3U];
            target.hpChange = ReadU32(payload, base + 4U);
            target.restHp = ReadU32(payload, base + 8U);
            target.hpChangeOrder = ReadU16(payload, base + 12U);
            event.targets.push_back(target);
        }
        skillDamageEvents_.push_back(std::move(event));
        return;
    }

    if (frame.opcode == kItemPickAck.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 10U) {
            Fail("TW2012 0x300A item-pick ACK payload must be exactly 10 bytes");
            return;
        }
        itemPickAcks_.push_back(ClientItemPickAck{
            ReadU16(payload, 0U),
            ReadU32(payload, 2U),
            ReadU16(payload, 6U),
            ReadU16(payload, 8U),
        });
        return;
    }

    if (frame.opcode == kSkillCooldown.wire) {
        const auto payload = Shine::ByteView(frame.payload.data(), frame.payload.size());
        if (payload.size() != 6U) {
            Fail("TW2012 0x4821 skill-cooldown payload must be exactly 6 bytes");
            return;
        }
        skillCooldowns_.push_back(ClientSkillCooldown{
            ReadU16(payload, 0U),
            ReadU32(payload, 2U),
        });
    }
}

const Shine::Protocol::Frame* GameFrameWork::firstWorldPopulationFrame() const noexcept {
    for (const auto& frame : zoneFrames_) {
        if (frame.opcode == kBriefInfoMob.wire) {
            return &frame;
        }
    }
    return nullptr;
}

bool GameFrameWork::RequestTarget(std::uint16_t handle) {
    if (state_ == GameFrameWorkState::Failed || !m_spZoneNet ||
        handle == 0U || handle == 0xFFFFU) {
        return false;
    }

    bool visible = false;
    for (const auto& mob : visibleMobs_) {
        if (mob.handle == handle) {
            visible = true;
            break;
        }
    }
    if (!visible) return false;

    Shine::ByteVector payload{
        static_cast<Shine::Byte>(handle & 0xFFU),
        static_cast<Shine::Byte>((handle >> 8U) & 0xFFU),
    };
    if (!m_spZoneNet->SendFrame(kBattleTargetRequest.wire, payload)) {
        Fail(m_spZoneNet->error());
        return false;
    }

    targetInfo_.reset();
    return true;
}

bool GameFrameWork::RequestNpcClick(std::uint16_t handle) {
    if (state_ == GameFrameWorkState::Failed || !m_spZoneNet ||
        handle == 0U || handle == 0xFFFFU) {
        return false;
    }

    bool visible = false;
    for (const auto& mob : visibleMobs_) {
        if (mob.handle == handle) {
            visible = true;
            break;
        }
    }
    if (!visible) return false;

    Shine::ByteVector payload{
        static_cast<Shine::Byte>(handle & 0xFFU),
        static_cast<Shine::Byte>((handle >> 8U) & 0xFFU),
    };
    if (!m_spZoneNet->SendFrame(kNpcClick.wire, payload)) {
        Fail(m_spZoneNet->error());
        return false;
    }

    npcMenuHandle_.reset();
    return true;
}

void GameFrameWork::ProcessWorldMgrNetMsg(Shine::ByteView bytes) {
    if (state_ == GameFrameWorkState::Failed) return;
    if (!m_spWorldMgrNet) {
        Fail("GameFrameWork lost its WorldManager Net");
        return;
    }

    auto frames = m_spWorldMgrNet->PushIncoming(bytes);
    if (!frames.ok()) {
        Fail(frames.error());
        return;
    }

    for (auto& frame : frames.value()) {
        HandlePostHandoffWorldOptionFrame(frame);
        worldMgrFrames_.push_back(std::move(frame));
        if (state_ == GameFrameWorkState::Failed) return;
    }
}

bool GameFrameWork::RequestPostHandoffWorldOptions() {
    if (state_ == GameFrameWorkState::Failed ||
        postHandoffWorldOptionsState_ != PostHandoffWorldOptionsState::NotStarted) {
        return false;
    }

    if (!SendWorldFrame(kCharacterOptionShortcutSizeRequest.wire)) return false;
    postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::AwaitingShortcutSizeAck;
    return true;
}

void GameFrameWork::HandlePostHandoffWorldOptionFrame(const Shine::Protocol::Frame& frame) {
    switch (postHandoffWorldOptionsState_) {
    case PostHandoffWorldOptionsState::NotStarted:
    case PostHandoffWorldOptionsState::Complete:
        return;

    case PostHandoffWorldOptionsState::AwaitingShortcutSizeAck:
        if (frame.opcode != kCharacterOptionShortcutSizeAck.wire) return;
        if (frame.payload.size() != 25) {
            Fail("TW2012 0x7005 shortcut-size ACK must be exactly 25 bytes");
            return;
        }
        if (!SendWorldFrame(kCharacterOptionWindowPositionRequest.wire)) return;
        postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::AwaitingWindowPositionAck;
        return;

    case PostHandoffWorldOptionsState::AwaitingWindowPositionAck:
        if (frame.opcode != kCharacterOptionWindowPositionAck.wire) return;
        if (frame.payload.size() != 393) {
            Fail("TW2012 0x700D window-position ACK must be exactly 393 bytes");
            return;
        }
        if (!SendWorldFrame(kPostHandoffAuxRequest.wire)) return;
        postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::AwaitingAuxAck;
        return;

    case PostHandoffWorldOptionsState::AwaitingAuxAck:
        if (frame.opcode != kPostHandoffAuxAck.wire) return;
        if (frame.payload.size() != 4) {
            Fail("TW2012 0x7C07 post-handoff ACK must be exactly 4 bytes");
            return;
        }
        postHandoffWorldOptionsState_ = PostHandoffWorldOptionsState::Complete;
        return;
    }
}

bool GameFrameWork::SendWorldFrame(std::uint16_t opcode) {
    if (!m_spWorldMgrNet) {
        Fail("GameFrameWork has no WorldManager Net");
        return false;
    }
    if (!m_spWorldMgrNet->SendFrame(opcode, {})) {
        Fail(m_spWorldMgrNet->error());
        return false;
    }
    return true;
}

void GameFrameWork::Fail(std::string message) {
    error_ = std::move(message);
    state_ = GameFrameWorkState::Failed;
}
