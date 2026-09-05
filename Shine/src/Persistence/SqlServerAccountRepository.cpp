#include "Persistence/SqlServerAccountRepository.h"

#include <sqlext.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace Shine::Persistence {
namespace {

bool Succeeded(SQLRETURN rc) noexcept {
    return rc == SQL_SUCCESS || rc == SQL_SUCCESS_WITH_INFO;
}

bool IsSafeProcedureName(std::string_view name) noexcept {
    if (name.empty()) return false;
    return std::all_of(name.begin(), name.end(), [](unsigned char ch) {
        return std::isalnum(ch) || ch == '_' || ch == '.' || ch == '[' || ch == ']';
    });
}

std::vector<SQLWCHAR> ToSqlWide(std::string_view text) {
    // Milestone-1 TW fields are ASCII; the connection string/procedure are
    // expected to be ordinary Windows/SQL Server text. Preserve ASCII
    // exactly and reject malformed/non-ASCII bytes rather than silently
    // applying a locale-dependent ANSI conversion.
    std::vector<SQLWCHAR> out;
    out.reserve(text.size() + 1);
    for (unsigned char ch : text) {
        if (ch > 0x7F) {
            throw std::runtime_error("ODBC Milestone-1 text must be ASCII");
        }
        out.push_back(static_cast<SQLWCHAR>(ch));
    }
    out.push_back(0);
    return out;
}

class ConnectionHandle {
public:
    explicit ConnectionHandle(SQLHENV environment) {
        if (!Succeeded(SQLAllocHandle(SQL_HANDLE_DBC, environment, &handle_))) {
            throw std::runtime_error("SQLAllocHandle(SQL_HANDLE_DBC) failed");
        }
    }
    ~ConnectionHandle() {
        if (handle_ != SQL_NULL_HDBC) {
            SQLDisconnect(handle_);
            SQLFreeHandle(SQL_HANDLE_DBC, handle_);
        }
    }
    ConnectionHandle(const ConnectionHandle&) = delete;
    ConnectionHandle& operator=(const ConnectionHandle&) = delete;
    [[nodiscard]] SQLHDBC get() const noexcept { return handle_; }
private:
    SQLHDBC handle_{SQL_NULL_HDBC};
};

class StatementHandle {
public:
    explicit StatementHandle(SQLHDBC connection) {
        if (!Succeeded(SQLAllocHandle(SQL_HANDLE_STMT, connection, &handle_))) {
            throw std::runtime_error("SQLAllocHandle(SQL_HANDLE_STMT) failed");
        }
    }
    ~StatementHandle() {
        if (handle_ != SQL_NULL_HSTMT) SQLFreeHandle(SQL_HANDLE_STMT, handle_);
    }
    StatementHandle(const StatementHandle&) = delete;
    StatementHandle& operator=(const StatementHandle&) = delete;
    [[nodiscard]] SQLHSTMT get() const noexcept { return handle_; }
private:
    SQLHSTMT handle_{SQL_NULL_HSTMT};
};

}

Login::AuthResult ClassifyLoginOutputs(
    std::int32_t userNo, std::int32_t block, std::int32_t isLoginable) noexcept {
    if (userNo <= 0) return {Login::AuthStatus::Rejected, 0};
    if (block != 0) return {Login::AuthStatus::Blocked, 0};
    if (isLoginable <= 0) return {Login::AuthStatus::LoginDisabled, 0};
    return {Login::AuthStatus::Accepted, static_cast<std::uint32_t>(userNo)};
}

SqlServerAccountRepository::SqlServerAccountRepository(
    std::string connectionString, std::string procedureName)
    : connectionString_(std::move(connectionString)),
      procedureName_(std::move(procedureName)) {
    if (connectionString_.empty()) {
        throw std::invalid_argument("SQL Server connection string must not be empty");
    }
    if (!IsSafeProcedureName(procedureName_)) {
        throw std::invalid_argument("SQL login procedure name contains unsupported characters");
    }
}

Login::AuthResult SqlServerAccountRepository::AuthenticateTwSession(
    const Protocol::TW2012::TwLoginIdentity& identity) {
    try {
        ConnectionHandle connection(environment_.handle());
        SQLSetConnectAttr(connection.get(), SQL_LOGIN_TIMEOUT,
                          reinterpret_cast<SQLPOINTER>(3), 0);

        auto connectionString = ToSqlWide(connectionString_);
        SQLWCHAR outConnection[1024]{};
        SQLSMALLINT outLength = 0;
        const auto connectRc = SQLDriverConnectW(
            connection.get(), nullptr,
            connectionString.data(), SQL_NTS,
            outConnection, static_cast<SQLSMALLINT>(std::size(outConnection)),
            &outLength, SQL_DRIVER_NOPROMPT);
        if (!Succeeded(connectRc)) {
            return {Login::AuthStatus::BackendUnavailable, 0};
        }

        StatementHandle statement(connection.get());
        const std::string callText = "{CALL " + procedureName_ + "(?,?,?,?,?,?)}";
        auto callTextWide = ToSqlWide(callText);
        if (!Succeeded(SQLPrepareW(statement.get(), callTextWide.data(), SQL_NTS))) {
            return {Login::AuthStatus::BackendUnavailable, 0};
        }

        auto user = ToSqlWide(identity.username);
        auto serial = ToSqlWide(identity.serial);
        SQLLEN userIndicator = SQL_NTS;
        SQLLEN serialIndicator = SQL_NTS;
        std::int32_t userNo = 0;
        SQLCHAR authId = 0;
        std::int32_t block = 0;
        std::int32_t isLoginable = 0;
        SQLLEN userNoIndicator = 0;
        SQLLEN authIdIndicator = 0;
        SQLLEN blockIndicator = 0;
        SQLLEN loginableIndicator = 0;

        auto bind = [&](SQLUSMALLINT index, SQLSMALLINT ioType,
                        SQLSMALLINT valueType, SQLSMALLINT parameterType,
                        SQLULEN columnSize, SQLPOINTER value, SQLLEN bufferLength,
                        SQLLEN* indicator) {
            return Succeeded(SQLBindParameter(statement.get(), index, ioType,
                valueType, parameterType, columnSize, 0, value, bufferLength, indicator));
        };

        if (!bind(1, SQL_PARAM_INPUT, SQL_C_WCHAR, SQL_WVARCHAR,
                  identity.username.size(), user.data(),
                  static_cast<SQLLEN>(user.size() * sizeof(SQLWCHAR)), &userIndicator) ||
            !bind(2, SQL_PARAM_INPUT, SQL_C_WCHAR, SQL_WVARCHAR,
                  identity.serial.size(), serial.data(),
                  static_cast<SQLLEN>(serial.size() * sizeof(SQLWCHAR)), &serialIndicator) ||
            !bind(3, SQL_PARAM_OUTPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &userNo, sizeof(userNo), &userNoIndicator) ||
            !bind(4, SQL_PARAM_OUTPUT, SQL_C_UTINYINT, SQL_TINYINT,
                  0, &authId, sizeof(authId), &authIdIndicator) ||
            !bind(5, SQL_PARAM_OUTPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &block, sizeof(block), &blockIndicator) ||
            !bind(6, SQL_PARAM_OUTPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &isLoginable, sizeof(isLoginable), &loginableIndicator)) {
            return {Login::AuthStatus::BackendUnavailable, 0};
        }

        if (!Succeeded(SQLExecute(statement.get()))) {
            return {Login::AuthStatus::BackendUnavailable, 0};
        }

        if (userNoIndicator == SQL_NULL_DATA || blockIndicator == SQL_NULL_DATA ||
            loginableIndicator == SQL_NULL_DATA) {
            return {Login::AuthStatus::BackendUnavailable, 0};
        }

        return ClassifyLoginOutputs(userNo, block, isLoginable);
    } catch (...) {
        return {Login::AuthStatus::BackendUnavailable, 0};
    }
}

}
