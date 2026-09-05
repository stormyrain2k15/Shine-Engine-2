#pragma once
#include "Login/AccountRepository.h"

struct FakeAccountRepository : Shine::Login::IAccountRepository {
    Shine::Login::AuthResult next{Shine::Login::AuthStatus::Rejected, 0};
    Shine::Protocol::TW2012::TwLoginIdentity last{};
    int calls = 0;

    Shine::Login::AuthResult AuthenticateTwSession(
        const Shine::Protocol::TW2012::TwLoginIdentity& identity) override {
        ++calls;
        last = identity;
        return next;
    }
};
