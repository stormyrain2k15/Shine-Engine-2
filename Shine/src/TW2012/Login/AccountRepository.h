#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <cstdint>

namespace Shine::TW2012::Login {
enum class AuthStatus {
    Accepted,
    Rejected,
    Blocked,
    LoginDisabled,
    BackendUnavailable
};

struct AuthResult {
    AuthStatus status{AuthStatus::Rejected};
    std::uint32_t accountId{};
};

class IAccountRepository {
public:
    virtual ~IAccountRepository() = default;
    virtual AuthResult Authenticate(const Protocol::TW2012::TwLoginIdentity& identity) = 0;
    virtual AuthResult AuthenticateAra(const Protocol::TW2012::TwLoginIdentity& identity) {
        return Authenticate(identity);
    }
};
}
