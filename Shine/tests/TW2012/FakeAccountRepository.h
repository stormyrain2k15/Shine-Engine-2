#pragma once

#include "TW2012/Login/AccountRepository.h"

namespace Shine::TW2012::Tests {
class FakeAccountRepository final : public Login::IAccountRepository {
public:
    Login::AuthResult Authenticate(const Protocol::TW2012::TwLoginIdentity& identity) override {
        ++calls;
        last = identity;
        return next;
    }

    int calls{0};
    Protocol::TW2012::TwLoginIdentity last;
    Login::AuthResult next{};
};
}
