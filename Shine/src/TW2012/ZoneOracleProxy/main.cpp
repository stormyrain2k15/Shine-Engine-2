#include "Net/TcpClient.h"
#include "Net/TcpServer.h"
#include "Net/WinSockRuntime.h"
#include "Protocol/FrameCodec.h"
#include "Protocol/TW2012/Opcodes.h"
#include "Protocol/TW2012/RetailZoneOracleBridge.h"
#include "Protocol/TW2012/ZonePackets.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

namespace {
using namespace Shine;
using namespace Shine::Protocol;
using namespace Shine::Protocol::TW2012;

constexpr std::string_view kCn2012ChecksumBlock =
    "a985769e6dd0d75db073b21ce372075941cb11d658593b0604b2eee30510903a6f4c7a21c32b274e3060c2e1e73e4ae3"
    "0994dad6f41c1ced5865d4ba905a01fbbccf6d54fa636ece75cdf52f776b9d47073b53a9b86d6b628242fa237ad636e1"
    "1046be5cd5eb1c8fd6b774417b935cb68bab0cfbe71c71ebb89862bb10acecdaca00006d313f79b86106b8e03323c0df"
    "58f8339e778ff4747ca36e68dd3ccf924bed62b48d1b2215d914fb63c60ec12db2896a027826975d73e5aa784dd538bc"
    "9f80fa87ef48aeebd92858dbe78d7ff44fa7d886bf6634b1458696ea886caeaf32f0fecb9dd52adf2605a4a4c4061d2a"
    "1fcb9974dd06f165cc6c93a4369f1ab9417f5054872ca1d2f8fca5b15a56d29bce8ae8996dd84bd32dda40eca3216922"
    "67f4f892047db49155ff251632d06af39ee08dd9f14b9f648bda2fbd314c0acaf5d0c60aae67c8932971f4198c02dfef"
    "715e17a4a0691c3e430840af688dc6cc4f76b912b6889b83ed977d3f982c2c796eafd6fa9278d9d4731abad57d835cd7"
    "34c1618b12647bc5d10149d41239813b248c09d62ee6ff12d5770c55b01b23109fbde565d07a91d071a565dba455adf8"
    "469bb9ea63fbbf9f1d6440d828990b65ca324a85f67838085a9b673344af79fb18e82edacdc70d33d0afa5897beed3f1";

static_assert(kCn2012ChecksumBlock.size() == kMapLoginChecksumSize);

std::array<Byte, kMapLoginChecksumSize> CnChecksums() {
    std::array<Byte, kMapLoginChecksumSize> out{};
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<Byte>(kCn2012ChecksumBlock[i]);
    }
    return out;
}

std::uint16_t ParsePort(const char* text, std::uint16_t fallback) {
    if (text == nullptr) return fallback;
    const auto value = std::strtoul(text, nullptr, 10);
    if (value == 0 || value > 65535) return fallback;
    return static_cast<std::uint16_t>(value);
}

void ServeSession(
    std::unique_ptr<Shine::Net::TcpConnection> client,
    const std::string& upstreamHost,
    std::uint16_t upstreamPort) {
    auto upstreamResult = Shine::Net::ConnectTcp(upstreamHost, upstreamPort);
    if (!upstreamResult.ok()) {
        std::cerr << "[tw2012-zone-oracle] upstream connect failed: "
                  << upstreamResult.error() << '\n';
        client->Close();
        return;
    }
    auto upstream = std::move(upstreamResult).value();

    std::mutex seedMutex;
    std::condition_variable seedCv;
    int xorPosition = -1;
    std::atomic_bool stopping{false};

    std::thread serverToClient([&]() {
        ByteVector seedProbeBuffer;
        std::array<Byte, 4096> buffer{};

        while (!stopping.load() && upstream->IsOpen() && client->IsOpen()) {
            auto received = upstream->Receive(buffer);
            if (!received.ok() || received.value() == 0) break;

            if (xorPosition < 0) {
                seedProbeBuffer.insert(
                    seedProbeBuffer.end(),
                    buffer.begin(),
                    buffer.begin() + static_cast<std::ptrdiff_t>(received.value()));

                for (;;) {
                    const auto probe = ProbeFrame(seedProbeBuffer);
                    if (probe.status != FrameProbeStatus::Ready) break;

                    ByteVector raw(
                        seedProbeBuffer.begin(),
                        seedProbeBuffer.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));
                    seedProbeBuffer.erase(
                        seedProbeBuffer.begin(),
                        seedProbeBuffer.begin() + static_cast<std::ptrdiff_t>(probe.totalBytes));

                    auto frame = DecodeFrame(raw);
                    if (frame.ok() && frame.value().opcode == kSeedAck.wire &&
                        frame.value().payload.size() == 2) {
                        const auto seed = static_cast<int>(frame.value().payload[0]) |
                            (static_cast<int>(frame.value().payload[1]) << 8);
                        {
                            std::lock_guard<std::mutex> lock(seedMutex);
                            xorPosition = seed;
                        }
                        seedCv.notify_all();
                        std::cerr << "[tw2012-zone-oracle] retail Zone seed xor_position="
                                  << seed << '\n';
                        seedProbeBuffer.clear();
                        break;
                    }
                }
            }

            client->Send(ByteView(buffer.data(), received.value()));
            if (!client->IsOpen()) break;
        }

        stopping.store(true);
        seedCv.notify_all();
        client->Close();
        upstream->Close();
    });

    std::optional<RetailZoneOracleBridge> bridge;
    std::array<Byte, 4096> buffer{};

    while (!stopping.load() && client->IsOpen() && upstream->IsOpen()) {
        auto received = client->Receive(buffer);
        if (!received.ok() || received.value() == 0) break;

        if (!bridge.has_value()) {
            std::unique_lock<std::mutex> lock(seedMutex);
            seedCv.wait(lock, [&]() { return xorPosition >= 0 || stopping.load(); });
            if (stopping.load()) break;
            bridge.emplace(static_cast<std::uint16_t>(xorPosition), CnChecksums());
        }

        const auto before = bridge->rewritten_map_login_count();
        auto rewritten = bridge->Push(ByteView(buffer.data(), received.value()));
        if (!rewritten.ok()) {
            std::cerr << "[tw2012-zone-oracle] client stream rejected: "
                      << rewritten.error() << '\n';
            break;
        }

        if (!rewritten.value().empty()) {
            upstream->Send(rewritten.value());
            if (!upstream->IsOpen()) break;
        }

        if (bridge->rewritten_map_login_count() != before) {
            std::cerr << "[tw2012-zone-oracle] rewrote 0x1801 checksum block TW->CN "
                      << "files=30 bytes=960 first="
                      << kCn2012ChecksumBlock.substr(0, 32)
                      << '\n';
        }
    }

    stopping.store(true);
    client->Close();
    upstream->Close();
    seedCv.notify_all();
    if (serverToClient.joinable()) serverToClient.join();
    std::cerr << "[tw2012-zone-oracle] session closed\n";
}
}

int main(int argc, char** argv) {
    try {
        const auto listenPort = ParsePort(argc > 1 ? argv[1] : nullptr, 9121);
        const auto upstreamPort = ParsePort(argc > 2 ? argv[2] : nullptr, 9120);
        const std::string upstreamHost = argc > 3 ? argv[3] : "127.0.0.1";

        Shine::Net::WinSockRuntime winsock;
        Shine::Net::TcpServer server("127.0.0.1", listenPort);

        std::cerr << "[tw2012-zone-oracle-build] RZ1-checksum-bridge\n"
                  << "Shine TW2012 Retail Zone Oracle Proxy\n"
                  << "  listen:   127.0.0.1:" << listenPort << '\n'
                  << "  upstream: " << upstreamHost << ':' << upstreamPort << '\n'
                  << "  rewrite:  client 0x1801 checksum bytes 18..977 only\n"
                  << "  target:   exact CN-2012-Server.zip 30-file checksum set\n"
                  << std::flush;

        for (;;) {
            auto accepted = server.Accept();
            if (!accepted.ok()) {
                std::cerr << "[tw2012-zone-oracle] accept failed: "
                          << accepted.error() << '\n';
                continue;
            }
            std::cerr << "[tw2012-zone-oracle] TW client connected\n";
            std::thread(
                ServeSession,
                std::move(accepted).value(),
                upstreamHost,
                upstreamPort).detach();
        }
    } catch (const std::exception& ex) {
        std::cerr << "Shine TW2012 Retail Zone Oracle Proxy fatal: "
                  << ex.what() << '\n';
        return 1;
    }
}
