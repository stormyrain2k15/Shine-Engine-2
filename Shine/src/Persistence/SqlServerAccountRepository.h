#pragma once

#include "Login/AccountRepository.h"
#include "Persistence/OdbcEnvironment.h"

#include <cstdint>
#include <string>

namespace Shine::Persistence {

[[nodiscard]] Login::AuthResult ClassifyLoginOutputs(
    std::int32_t userNo, std::int32_t block, std::int32_t isLoginable) noexcept;

class SqlServerAccountRepository final : public Login::IAccountRepository {
public:
    explicit SqlServerAccountRepository(
        std::string connectionString,
        std::string procedureName = "dbo.usp_User_loginGame");

    Login::AuthResult AuthenticateTwSession(
        const Protocol::TW2012::TwLoginIdentity& identity) override;

private:
    OdbcEnvironment environment_;
    std::string connectionString_;
    std::string procedureName_;
};

}
