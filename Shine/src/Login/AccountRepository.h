#pragma once

#include "Protocol/TW2012/LoginPackets.h"

#include <cstdint>

namespace Shine::Login {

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
    virtual AuthResult AuthenticateTwSession(
        const Protocol::TW2012::TwLoginIdentity& identity) = 0;
};

}
