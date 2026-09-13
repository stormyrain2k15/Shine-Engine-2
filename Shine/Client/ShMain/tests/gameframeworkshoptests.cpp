#include "GameFrameWork.h"

#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/NpcMenuPackets.h"
#include "Protocol/TW2012/Opcodes.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>

namespace {

using Shine::ByteVector;
using Shine::ByteView;
using Shine::Protocol::Frame;
using namespace Shine::Protocol::TW2012;

#define CHECK(expr)                                                                            \
    do {                                                                                       \
        if (!(expr)) {                                                                         \
            std::cerr << "CHECK failed: " #expr " at " << __FILE__ << ':' << __LINE__ << '\n'; \
            std::exit(1);                                                                      \
        }                                                                                      \
    } while (false)

ByteVector ServerFrame(std::uint16_t opcode, ByteVector payload = {}) {
    auto encoded = Shine::Protocol::EncodeFrame(Frame{opcode, std::move(payload)});
    CHECK(encoded.ok());
    return std::move(encoded).value();
}

MapLoginAck MakeMapLogin() {
    MapLoginAck ack;
    ack.characterHandle = 0x77U;
    return ack;
}

void AppendU16(ByteVector& bytes, std::uint16_t value) {
    bytes.push_back(static_cast<Shine::Byte>(value & 0xFFU));
    bytes.push_back(static_cast<Shine::Byte>((value >> 8U) & 0xFFU));
}

ByteVector MakeShopPayload(std::uint16_t handle) {
    ByteVector payload;
    AppendU16(payload, 2U);
    AppendU16(payload, handle);
    payload.push_back(3U);
    AppendU16(payload, 0x1234U);
    payload.push_back(9U);
    AppendU16(payload, 0x5678U);
    return payload;
}

void TestDecodesNpcShopTables() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    game.ProcessZoneNetMsg(ServerFrame(kMenuShopTableWeapon.wire, MakeShopPayload(0x4321U)));
    game.ProcessZoneNetMsg(ServerFrame(kMenuShopTableSkill.wire, MakeShopPayload(0x4321U)));
    game.ProcessZoneNetMsg(ServerFrame(kMenuShopTableItem.wire, MakeShopPayload(0x4321U)));

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.npcShopTables().size() == 3U);

    const auto& weapon = game.npcShopTables()[0];
    CHECK(weapon.kind == NpcShopKind::Weapon);
    CHECK(weapon.npcHandle == 0x4321U);
    CHECK(weapon.entries.size() == 2U);
    CHECK(weapon.entries[0].slot == 3U);
    CHECK(weapon.entries[0].itemId == 0x1234U);
    CHECK(weapon.entries[1].slot == 9U);
    CHECK(weapon.entries[1].itemId == 0x5678U);

    CHECK(game.npcShopTables()[1].kind == NpcShopKind::Skill);
    CHECK(game.npcShopTables()[2].kind == NpcShopKind::Item);
}

void TestDecodesRetailStoragePagesWithoutNamingOpaqueBytes() {
    auto zoneNet = std::make_shared<Net>([](ByteView) {});
    auto worldNet = std::make_shared<Net>([](ByteView) {});
    GameFrameWork game(zoneNet, worldNet, MakeMapLogin());

    constexpr std::uint8_t pages[] = {3U, 0U, 1U, 2U};
    for (const auto page : pages) {
        ByteVector payload(13U, 0U);
        payload[0] = 0xABU;
        payload[8] = 0x10U;
        payload[9] = page;
        payload[12] = 0xCDU;
        game.ProcessZoneNetMsg(ServerFrame(kMenuOpenStorage.wire, payload));
    }

    CHECK(game.state() == GameFrameWorkState::Active);
    CHECK(game.storageOpenPages().size() == 4U);
    for (std::size_t i = 0; i < 4U; ++i) {
        CHECK(game.storageOpenPages()[i].page == pages[i]);
        CHECK(game.storageOpenPages()[i].raw[8] == 0x10U);
    }
    CHECK(game.storageOpenPages()[0].raw[0] == 0xABU);
    CHECK(game.storageOpenPages()[0].raw[12] == 0xCDU);
}

void TestRejectsMalformedNpcShopAndStorageFrames() {
    auto worldNet = std::make_shared<Net>([](ByteView) {});

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        ByteVector payload;
        AppendU16(payload, 2U);
        AppendU16(payload, 0x4321U);
        payload.push_back(3U);
        AppendU16(payload, 0x1234U);
        game.ProcessZoneNetMsg(ServerFrame(kMenuShopTableItem.wire, payload));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }

    {
        auto zoneNet = std::make_shared<Net>([](ByteView) {});
        GameFrameWork game(zoneNet, worldNet, MakeMapLogin());
        game.ProcessZoneNetMsg(ServerFrame(kMenuOpenStorage.wire, ByteVector(12U, 0U)));
        CHECK(game.state() == GameFrameWorkState::Failed);
    }
}

} // namespace

int main() {
    TestDecodesNpcShopTables();
    TestDecodesRetailStoragePagesWithoutNamingOpaqueBytes();
    TestRejectsMalformedNpcShopAndStorageFrames();
    std::cout << "GAME_FRAMEWORK_SHOP_TESTS=PASS\n";
    return 0;
}
