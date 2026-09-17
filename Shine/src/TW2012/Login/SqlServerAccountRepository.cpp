#include "TW2012/Login/SqlServerAccountRepository.h"

#include "Protocol/Ara2016/LoginPackets.h"

#include <sqlext.h>

#include <algorithm>
#include <cctype>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Shine::TW2012::Login {
namespace {
bool Succeeded(SQLRETURN rc) noexcept {
    return rc == SQL_SUCCESS || rc == SQL_SUCCESS_WITH_INFO;
}

std::vector<SQLWCHAR> ToSqlWide(std::string_view text) {
    std::vector<SQLWCHAR> out;
    out.reserve(text.size() + 1);
    for (const unsigned char ch : text) {
        if (ch > 0x7F) throw std::runtime_error("TW2012 Login ODBC text must be ASCII");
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

bool IsSafeProcedureName(std::string_view name) noexcept {
    if (name.empty()) return false;
    return std::all_of(name.begin(), name.end(), [](const unsigned char ch) {
        return std::isalnum(ch) || ch == '_' || ch == '.' || ch == '[' || ch == ']';
    });
}

AuthResult ClassifyLoginOutputs(
    std::int32_t userNo, std::int32_t block, std::int32_t isLoginable) noexcept {
    if (userNo <= 0) return {AuthStatus::Rejected, 0};
    if (block != 0) return {AuthStatus::Blocked, 0};
    if (isLoginable <= 0) return {AuthStatus::LoginDisabled, 0};
    return {AuthStatus::Accepted, static_cast<std::uint32_t>(userNo)};
}

SqlServerAccountRepository::SqlServerAccountRepository(
    std::string connectionString,
    std::string procedureName,
    DiagnosticSink diagnostics)
    : connectionString_(std::move(connectionString)),
      procedureName_(std::move(procedureName)),
      diagnostics_(std::move(diagnostics)) {
    if (connectionString_.empty()) {
        throw std::invalid_argument("SQL Server connection string must not be empty");
    }
    if (!IsSafeProcedureName(procedureName_)) {
        throw std::invalid_argument("SQL login procedure name contains unsupported characters");
    }
}

void SqlServerAccountRepository::LogDiagnostic(
    SQLSMALLINT handleType,
    SQLHANDLE handle,
    std::string_view operation) const {
    if (!diagnostics_ || handle == SQL_NULL_HANDLE) return;

    for (SQLSMALLINT record = 1;; ++record) {
        SQLCHAR state[6]{};
        SQLINTEGER nativeError = 0;
        SQLCHAR message[2]{};
        SQLSMALLINT messageLength = 0;
        const auto rc = SQLGetDiagRecA(
            handleType,
            handle,
            record,
            state,
            &nativeError,
            message,
            static_cast<SQLSMALLINT>(sizeof(message)),
            &messageLength);
        if (rc == SQL_NO_DATA) break;
        if (!Succeeded(rc)) break;

        std::string stateText(reinterpret_cast<const char*>(state), 5);
        diagnostics_(std::string(operation) +
                     " SQLSTATE=" + stateText +
                     " native=" + std::to_string(nativeError));
    }
}

AuthResult SqlServerAccountRepository::Authenticate(
    const Protocol::TW2012::TwLoginIdentity& identity) {
    return AuthenticateWithProcedure(
        identity,
        procedureName_,
        Protocol::TW2012::kUsernameWidth,
        Protocol::TW2012::kSerialWidth);
}

AuthResult SqlServerAccountRepository::AuthenticateAra(
    const Protocol::TW2012::TwLoginIdentity& identity) {
    return AuthenticateWithProcedure(
        identity,
        kAraLoginProcedureName,
        Protocol::Ara2016::kUsUserNameWidth,
        Protocol::Ara2016::kUsPasswordFieldWidth);
}

AuthResult SqlServerAccountRepository::AuthenticateWithProcedure(
    const Protocol::TW2012::TwLoginIdentity& identity,
    std::string_view procedureName,
    std::size_t usernameWidth,
    std::size_t passwordWidth) {
    std::scoped_lock lock(mutex_);
    try {
        ConnectionHandle connection(environment_.handle());
        SQLSetConnectAttr(
            connection.get(), SQL_LOGIN_TIMEOUT,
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
            LogDiagnostic(SQL_HANDLE_DBC, connection.get(), "SQLDriverConnectW");
            return {AuthStatus::BackendUnavailable, 0};
        }

        StatementHandle statement(connection.get());
        const std::string callText =
            "{CALL " + std::string(procedureName) + "(?,?,?,?,?,?)}";
        auto callTextWide = ToSqlWide(callText);
        if (!Succeeded(SQLPrepareW(statement.get(), callTextWide.data(), SQL_NTS))) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLPrepareW");
            return {AuthStatus::BackendUnavailable, 0};
        }

        auto username = ToSqlWide(identity.username);
        auto serial = ToSqlWide(identity.serial);
        SQLLEN usernameIndicator = SQL_NTS;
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
            return Succeeded(SQLBindParameter(
                statement.get(), index, ioType, valueType, parameterType,
                columnSize, 0, value, bufferLength, indicator));
        };

        if (!bind(1, SQL_PARAM_INPUT, SQL_C_WCHAR, SQL_WVARCHAR,
                  static_cast<SQLULEN>(usernameWidth), username.data(),
                  static_cast<SQLLEN>(username.size() * sizeof(SQLWCHAR)), &usernameIndicator) ||
            !bind(2, SQL_PARAM_INPUT, SQL_C_WCHAR, SQL_WVARCHAR,
                  static_cast<SQLULEN>(passwordWidth), serial.data(),
                  static_cast<SQLLEN>(serial.size() * sizeof(SQLWCHAR)), &serialIndicator) ||
            !bind(3, SQL_PARAM_OUTPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &userNo, sizeof(userNo), &userNoIndicator) ||
            !bind(4, SQL_PARAM_OUTPUT, SQL_C_UTINYINT, SQL_TINYINT,
                  0, &authId, sizeof(authId), &authIdIndicator) ||
            !bind(5, SQL_PARAM_OUTPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &block, sizeof(block), &blockIndicator) ||
            !bind(6, SQL_PARAM_OUTPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &isLoginable, sizeof(isLoginable), &loginableIndicator)) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLBindParameter");
            return {AuthStatus::BackendUnavailable, 0};
        }

        if (!Succeeded(SQLExecute(statement.get()))) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLExecute");
            return {AuthStatus::BackendUnavailable, 0};
        }
        if (userNoIndicator == SQL_NULL_DATA || blockIndicator == SQL_NULL_DATA ||
            loginableIndicator == SQL_NULL_DATA) {
            if (diagnostics_) diagnostics_("SQLExecute returned NULL required login outputs");
            return {AuthStatus::BackendUnavailable, 0};
        }

        return ClassifyLoginOutputs(userNo, block, isLoginable);
    } catch (const std::exception& ex) {
        if (diagnostics_) diagnostics_(std::string("ODBC exception: ") + ex.what());
        return {AuthStatus::BackendUnavailable, 0};
    } catch (...) {
        if (diagnostics_) diagnostics_("ODBC exception: unknown failure");
        return {AuthStatus::BackendUnavailable, 0};
    }
}
}
