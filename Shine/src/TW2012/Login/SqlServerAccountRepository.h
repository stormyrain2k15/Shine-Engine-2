#pragma once

#include "Persistence/OdbcEnvironment.h"
#include "TW2012/Login/AccountRepository.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>

namespace Shine::TW2012::Login {
inline constexpr std::string_view kAraLoginProcedureName = "dbo.usp_User_loginGame_AR";

[[nodiscard]] bool IsSafeProcedureName(std::string_view name) noexcept;
[[nodiscard]] AuthResult ClassifyLoginOutputs(
    std::int32_t userNo, std::int32_t block, std::int32_t isLoginable) noexcept;

class SqlServerAccountRepository final : public IAccountRepository {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;

    SqlServerAccountRepository(std::string connectionString,
                               std::string procedureName,
                               DiagnosticSink diagnostics = {});
    AuthResult Authenticate(const Protocol::TW2012::TwLoginIdentity& identity) override;
    AuthResult AuthenticateAra(const Protocol::TW2012::TwLoginIdentity& identity) override;

private:
    AuthResult AuthenticateWithProcedure(
        const Protocol::TW2012::TwLoginIdentity& identity,
        std::string_view procedureName,
        std::size_t usernameWidth,
        std::size_t passwordWidth);
    void LogDiagnostic(SQLSMALLINT handleType,
                       SQLHANDLE handle,
                       std::string_view operation) const;

    Persistence::OdbcEnvironment environment_;
    std::string connectionString_;
    std::string procedureName_;
    DiagnosticSink diagnostics_;
    std::mutex mutex_;
};
}
