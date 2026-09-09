#include "TW2012/CharacterService/SqlServerCharacterRepository.h"

#include "Protocol/TW2012/ItemDbPackets.h"

#include <sqlext.h>

#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Shine::TW2012::CharacterService {
namespace {

bool Succeeded(SQLRETURN rc) noexcept {
    return rc == SQL_SUCCESS || rc == SQL_SUCCESS_WITH_INFO;
}

std::vector<SQLWCHAR> ToSqlWide(std::string_view text) {
    std::vector<SQLWCHAR> out;
    out.reserve(text.size() + 1U);
    for (const unsigned char ch : text) {
        if (ch > 0x7FU) throw std::runtime_error("TW2012 item ODBC text must be ASCII");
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

ItemRelocateStatus SqlServerCharacterRepository::RelocateItem(
    const DurableItemRelocateRequest& request) {
    using namespace Protocol::TW2012;
    std::scoped_lock lock(mutex_);

    try {
        ConnectionHandle connection(environment_.handle());
        SQLSetConnectAttr(
            connection.get(), SQL_LOGIN_TIMEOUT,
            reinterpret_cast<SQLPOINTER>(3), 0);

        auto connectionText = ToSqlWide(connectionString_);
        SQLWCHAR outConnection[1024]{};
        SQLSMALLINT outLength = 0;
        if (!Succeeded(SQLDriverConnectW(
                connection.get(), nullptr, connectionText.data(), SQL_NTS,
                outConnection, static_cast<SQLSMALLINT>(std::size(outConnection)),
                &outLength, SQL_DRIVER_NOPROMPT))) {
            LogDiagnostic(SQL_HANDLE_DBC, connection.get(), "SQLDriverConnectW item relocate");
            return ItemRelocateStatus::DatabaseFailure;
        }

        const auto drainResults = [&](SQLHSTMT statement, std::string_view operation) {
            for (;;) {
                const auto rc = SQLMoreResults(statement);
                if (rc == SQL_NO_DATA) return true;
                if (!Succeeded(rc)) {
                    LogDiagnostic(SQL_HANDLE_STMT, statement, operation);
                    return false;
                }
            }
        };

        SQLBIGINT itemKey = static_cast<SQLBIGINT>(request.itemKey);
        SQLINTEGER ownerFrom = static_cast<SQLINTEGER>(request.ownerFrom);
        SQLLEN itemKeyIndicator = 0;
        SQLLEN ownerFromIndicator = 0;
        SQLCHAR validOwnerRet = 3U;
        SQLLEN validOwnerRetIndicator = 0;

        StatementHandle validOwner(connection.get());
        auto validOwnerText = ToSqlWide(
            "{CALL World00_Character.dbo.p_Item_IsValidOwner(?,?,?)}");
        if (!Succeeded(SQLPrepareW(validOwner.get(), validOwnerText.data(), SQL_NTS))) {
            LogDiagnostic(SQL_HANDLE_STMT, validOwner.get(), "SQLPrepareW p_Item_IsValidOwner");
            return ItemRelocateStatus::DatabaseFailure;
        }

        if (!Succeeded(SQLBindParameter(
                validOwner.get(), 1, SQL_PARAM_INPUT,
                SQL_C_SBIGINT, SQL_BIGINT, 0, 0,
                &itemKey, sizeof(itemKey), &itemKeyIndicator)) ||
            !Succeeded(SQLBindParameter(
                validOwner.get(), 2, SQL_PARAM_INPUT,
                SQL_C_SLONG, SQL_INTEGER, 0, 0,
                &ownerFrom, sizeof(ownerFrom), &ownerFromIndicator)) ||
            !Succeeded(SQLBindParameter(
                validOwner.get(), 3, SQL_PARAM_OUTPUT,
                SQL_C_UTINYINT, SQL_TINYINT, 0, 0,
                &validOwnerRet, sizeof(validOwnerRet), &validOwnerRetIndicator))) {
            LogDiagnostic(SQL_HANDLE_STMT, validOwner.get(), "SQLBindParameter p_Item_IsValidOwner");
            return ItemRelocateStatus::DatabaseFailure;
        }

        if (!Succeeded(SQLExecute(validOwner.get()))) {
            LogDiagnostic(SQL_HANDLE_STMT, validOwner.get(), "SQLExecute p_Item_IsValidOwner");
            return ItemRelocateStatus::DatabaseFailure;
        }
        if (!drainResults(validOwner.get(), "SQLMoreResults p_Item_IsValidOwner") ||
            validOwnerRetIndicator == SQL_NULL_DATA) {
            return ItemRelocateStatus::DatabaseFailure;
        }

        if (validOwnerRet == 1U) return ItemRelocateStatus::NotFound;
        if (validOwnerRet == 2U) return ItemRelocateStatus::OwnerMismatch;
        if (validOwnerRet != 0U) return ItemRelocateStatus::DatabaseFailure;

        SQLINTEGER ownerTo = static_cast<SQLINTEGER>(request.ownerTo);
        SQLCHAR storageType = ItemStorageType(request.destinationLocation);
        SQLSMALLINT storage = static_cast<SQLSMALLINT>(
            ItemStorageSlot(request.destinationLocation));
        SQLCHAR setStorageRet = 0U;
        SQLLEN ownerToIndicator = 0;
        SQLLEN storageTypeIndicator = 0;
        SQLLEN storageIndicator = 0;
        SQLLEN setStorageRetIndicator = 0;

        StatementHandle setStorage(connection.get());
        auto setStorageText = ToSqlWide(
            "{CALL World00_Character.dbo.p_Item_SetStorageAndOwner(?,?,?,?,?)}");
        if (!Succeeded(SQLPrepareW(setStorage.get(), setStorageText.data(), SQL_NTS))) {
            LogDiagnostic(
                SQL_HANDLE_STMT, setStorage.get(),
                "SQLPrepareW p_Item_SetStorageAndOwner");
            return ItemRelocateStatus::DatabaseFailure;
        }

        if (!Succeeded(SQLBindParameter(
                setStorage.get(), 1, SQL_PARAM_INPUT,
                SQL_C_SBIGINT, SQL_BIGINT, 0, 0,
                &itemKey, sizeof(itemKey), &itemKeyIndicator)) ||
            !Succeeded(SQLBindParameter(
                setStorage.get(), 2, SQL_PARAM_INPUT,
                SQL_C_SLONG, SQL_INTEGER, 0, 0,
                &ownerTo, sizeof(ownerTo), &ownerToIndicator)) ||
            !Succeeded(SQLBindParameter(
                setStorage.get(), 3, SQL_PARAM_INPUT,
                SQL_C_UTINYINT, SQL_TINYINT, 0, 0,
                &storageType, sizeof(storageType), &storageTypeIndicator)) ||
            !Succeeded(SQLBindParameter(
                setStorage.get(), 4, SQL_PARAM_INPUT,
                SQL_C_SSHORT, SQL_SMALLINT, 0, 0,
                &storage, sizeof(storage), &storageIndicator)) ||
            !Succeeded(SQLBindParameter(
                setStorage.get(), 5, SQL_PARAM_OUTPUT,
                SQL_C_UTINYINT, SQL_TINYINT, 0, 0,
                &setStorageRet, sizeof(setStorageRet), &setStorageRetIndicator))) {
            LogDiagnostic(
                SQL_HANDLE_STMT, setStorage.get(),
                "SQLBindParameter p_Item_SetStorageAndOwner");
            return ItemRelocateStatus::DatabaseFailure;
        }

        if (!Succeeded(SQLExecute(setStorage.get()))) {
            LogDiagnostic(
                SQL_HANDLE_STMT, setStorage.get(),
                "SQLExecute p_Item_SetStorageAndOwner");
            return ItemRelocateStatus::DatabaseFailure;
        }
        if (!drainResults(setStorage.get(), "SQLMoreResults p_Item_SetStorageAndOwner") ||
            setStorageRetIndicator == SQL_NULL_DATA || setStorageRet != 1U) {
            return ItemRelocateStatus::DatabaseFailure;
        }

        return ItemRelocateStatus::Success;
    } catch (const std::exception& ex) {
        if (diagnostics_) {
            diagnostics_(std::string("ODBC item relocate exception: ") + ex.what());
        }
        return ItemRelocateStatus::DatabaseFailure;
    } catch (...) {
        if (diagnostics_) diagnostics_("ODBC item relocate exception: unknown failure");
        return ItemRelocateStatus::DatabaseFailure;
    }
}

}
