#include "TW2012/WorldManager/LoginControlClient.h"

#include "Net/TcpClient.h"
#include "Protocol/TW2012/LoginPackets.h"

#include <array>
#include <chrono>
#include <optional>
#include <sstream>
#include <thread>

namespace Shine::TW2012::WorldManager {
namespace {
int HexNibble(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return 10 + ch - 'a';
    if (ch >= 'A' && ch <= 'F') return 10 + ch - 'A';
    return -1;
}

std::optional<ByteVector> DecodeGuidHex(std::string_view value) {
    if (value.size() != Protocol::TW2012::kWorldTransferGuidWidth * 2) return std::nullopt;
    ByteVector guid;
    guid.reserve(Protocol::TW2012::kWorldTransferGuidWidth);
    for (std::size_t i = 0; i < value.size(); i += 2) {
        const int high = HexNibble(value[i]);
        const int low = HexNibble(value[i + 1]);
        if (high < 0 || low < 0) return std::nullopt;
        guid.push_back(static_cast<Byte>((high << 4) | low));
    }
    return guid;
}
}

LoginControlClient::LoginControlClient(
    const Config& config,
    TransferRegistry& transfers,
    DiagnosticSink diagnostics)
    : config_(config), transfers_(transfers), diagnostics_(std::move(diagnostics)) {}

void LoginControlClient::Run() {
    for (;;) {
        auto connected = Net::ConnectTcp(config_.loginAddress, config_.loginWorldPort);
        if (!connected.ok()) {
            Log("Login control connect failed: " + connected.error());
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        auto connection = std::move(connected).value();
        const std::string registration =
            "REGISTER " + std::to_string(config_.worldId) + ' ' +
            std::to_string(config_.status) + ' ' + config_.playerHost + ' ' +
            std::to_string(config_.playerPort) + "\n";
        connection->Send(ByteView(
            reinterpret_cast<const Byte*>(registration.data()), registration.size()));
        if (!connection->IsOpen()) {
            Log("Login control closed during registration");
            std::this_thread::sleep_for(std::chrono::seconds(1));
            continue;
        }
        Log("registered world=" + std::to_string(config_.worldId) +
            " status=" + std::to_string(config_.status) +
            " player=" + config_.playerHost + ':' + std::to_string(config_.playerPort));

        std::array<Byte, 1024> buffer{};
        std::string pending;
        while (connection->IsOpen()) {
            auto received = connection->Receive(buffer);
            if (!received.ok() || received.value() == 0) break;
            pending.append(reinterpret_cast<const char*>(buffer.data()), received.value());
            if (pending.size() > 4096) break;
            std::size_t newline = 0;
            while ((newline = pending.find('\n')) != std::string::npos) {
                std::string line = pending.substr(0, newline);
                pending.erase(0, newline + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (!HandleLine(line, *connection)) {
                    connection->Close();
                    break;
                }
            }
        }
        Log("Login control disconnected; retrying");
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

bool LoginControlClient::HandleLine(
    const std::string& line,
    Net::TcpConnection& connection) {
    std::istringstream input(line);
    std::string command;
    unsigned long account = 0;
    std::string guidHex;
    std::string extra;
    if (!(input >> command >> account >> guidHex) || (input >> extra) ||
        command != "TRANSFER" || account == 0 || account > 0xFFFFFFFFUL) {
        Log("invalid Login control line");
        return false;
    }

    const auto guid = DecodeGuidHex(guidHex);
    if (!guid || !transfers_.Add(static_cast<std::uint32_t>(account), *guid)) {
        Log("invalid Login transfer GUID");
        return false;
    }

    const std::string ready = "READY " + guidHex + "\n";
    connection.Send(ByteView(
        reinterpret_cast<const Byte*>(ready.data()), ready.size()));
    if (!connection.IsOpen()) return false;

    Log("prepared player transfer account=" + std::to_string(account));
    return true;
}

void LoginControlClient::Log(const std::string& message) const {
    if (diagnostics_) diagnostics_(message);
}

}
