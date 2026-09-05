#pragma once

#include "Persistence/OdbcEnvironment.h"
#include "TW2012/Login/AccountRepository.h"

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>

namespace Shine::TW2012::Login {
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

private:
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
