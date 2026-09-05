#pragma once

#include "Net/TcpConnection.h"
#include "TW2012/WorldManager/Config.h"
#include "TW2012/WorldManager/TransferRegistry.h"

#include <functional>
#include <string>

namespace Shine::TW2012::WorldManager {

class LoginControlClient {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;

    LoginControlClient(const Config& config,
                       TransferRegistry& transfers,
                       DiagnosticSink diagnostics = {});

    void Run();

private:
    bool HandleLine(const std::string& line, Net::TcpConnection& connection);
    void Log(const std::string& message) const;

    Config config_;
    TransferRegistry& transfers_;
    DiagnosticSink diagnostics_;
};

}
