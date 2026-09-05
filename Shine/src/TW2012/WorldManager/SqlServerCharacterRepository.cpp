#include "TW2012/WorldManager/SqlServerCharacterRepository.h"

#include <sqlext.h>

#include <array>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace Shine::TW2012::WorldManager {
namespace {
bool Succeeded(SQLRETURN rc) noexcept {
    return rc == SQL_SUCCESS || rc == SQL_SUCCESS_WITH_INFO;
}

std::vector<SQLWCHAR> ToSqlWide(std::string_view text) {
    std::vector<SQLWCHAR> out;
    out.reserve(text.size() + 1);
    for (const unsigned char ch : text) {
        if (ch > 0x7F) throw std::runtime_error("TW2012 character ODBC text must be ASCII");
        out.push_back(static_cast<SQLWCHAR>(ch));
    }
    out.push_back(0);
    return out;
}

std::string FromSqlWide(const SQLWCHAR* text, std::size_t capacity) {
    std::string out;
    for (std::size_t i = 0; i < capacity && text[i] != 0; ++i) {
        const auto ch = static_cast<unsigned long>(text[i]);
        if (ch > 0x7F) throw std::runtime_error("TW2012 character DB text is not ASCII");
        out.push_back(static_cast<char>(ch));
    }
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

bool HasDuplicateKeyDiagnostic(SQLHSTMT statement) {
    for (SQLSMALLINT record = 1;; ++record) {
        SQLCHAR state[6]{};
        SQLINTEGER nativeError = 0;
        SQLCHAR message[2]{};
        SQLSMALLINT messageLength = 0;
        const auto rc = SQLGetDiagRecA(
            SQL_HANDLE_STMT,
            statement,
            record,
            state,
            &nativeError,
            message,
            static_cast<SQLSMALLINT>(sizeof(message)),
            &messageLength);
        if (rc == SQL_NO_DATA) break;
        if (!Succeeded(rc)) break;
        if (nativeError == 2601 || nativeError == 2627) return true;
    }
    return false;
}

bool Connect(
    SQLHDBC connection,
    std::string_view connectionText,
    const std::function<void(SQLSMALLINT, SQLHANDLE, std::string_view)>& logDiagnostic) {
    SQLSetConnectAttr(
        connection, SQL_LOGIN_TIMEOUT,
        reinterpret_cast<SQLPOINTER>(3), 0);

    auto connectionString = ToSqlWide(connectionText);
    SQLWCHAR outConnection[1024]{};
    SQLSMALLINT outLength = 0;
    const auto rc = SQLDriverConnectW(
        connection, nullptr,
        connectionString.data(), SQL_NTS,
        outConnection, static_cast<SQLSMALLINT>(std::size(outConnection)),
        &outLength, SQL_DRIVER_NOPROMPT);
    if (Succeeded(rc)) return true;
    logDiagnostic(SQL_HANDLE_DBC, connection, "SQLDriverConnectW");
    return false;
}
}

SqlServerCharacterRepository::SqlServerCharacterRepository(
    std::string connectionString,
    DiagnosticSink diagnostics)
    : connectionString_(std::move(connectionString)),
      diagnostics_(std::move(diagnostics)) {
    if (connectionString_.empty()) {
        throw std::invalid_argument("SQL Server connection string must not be empty");
    }
}

void SqlServerCharacterRepository::LogDiagnostic(
    SQLSMALLINT handleType,
    SQLHANDLE handle,
    std::string_view operation) const {
    if (!diagnostics_ || handle == SQL_NULL_HANDLE) return;

    for (SQLSMALLINT record = 1;; ++record) {
        SQLCHAR state[6]{};
        SQLINTEGER nativeError = 0;
        std::array<SQLCHAR, 1024> message{};
        SQLSMALLINT messageLength = 0;
        const auto rc = SQLGetDiagRecA(
            handleType,
            handle,
            record,
            state,
            &nativeError,
            message.data(),
            static_cast<SQLSMALLINT>(message.size()),
            &messageLength);
        if (rc == SQL_NO_DATA) break;
        if (!Succeeded(rc)) break;

        diagnostics_(std::string(operation) +
                     " SQLSTATE=" + std::string(reinterpret_cast<const char*>(state), 5) +
                     " native=" + std::to_string(nativeError) +
                     " message=" + std::string(reinterpret_cast<const char*>(message.data())));
    }
}

Result<std::vector<Protocol::TW2012::AvatarInformation>>
SqlServerCharacterRepository::List(std::uint32_t accountId) {
    std::scoped_lock lock(mutex_);

    if (accountId == 0 || accountId > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) {
        return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
            "invalid account id for character roster");
    }

    try {
        ConnectionHandle connection(environment_.handle());
        const auto log = [this](SQLSMALLINT type, SQLHANDLE handle, std::string_view op) {
            LogDiagnostic(type, handle, op);
        };
        if (!Connect(connection.get(), connectionString_, log)) {
            return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                "character database connection failed");
        }

        StatementHandle statement(connection.get());
        auto query = ToSqlWide(
            "SELECT TOP (5) "
            "c.nCharNo,c.sID,c.nLevel,c.nSlotNo,c.sLoginZone,c.nLoginZoneX,c.nLoginZoneY,"
            "s.nRace,s.nClass,s.nGender,s.nHairType,s.nHairColor,s.nFaceShape "
            "FROM World00_Character.dbo.tCharacter c WITH (NOLOCK) "
            "INNER JOIN World00_Character.dbo.tCharacterShape s WITH (NOLOCK) "
            "ON s.nCharNo=c.nCharNo "
            "WHERE c.nUserNo=? AND c.bDeleted=0 "
            "ORDER BY c.nSlotNo,c.nCharNo");
        if (!Succeeded(SQLPrepareW(statement.get(), query.data(), SQL_NTS))) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLPrepareW character roster");
            return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                "character roster prepare failed");
        }

        std::int32_t userNo = static_cast<std::int32_t>(accountId);
        SQLLEN userNoIndicator = 0;
        if (!Succeeded(SQLBindParameter(
                statement.get(), 1, SQL_PARAM_INPUT,
                SQL_C_SLONG, SQL_INTEGER, 0, 0,
                &userNo, sizeof(userNo), &userNoIndicator))) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLBindParameter character roster");
            return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                "character roster bind failed");
        }

        const auto executeRc = SQLExecute(statement.get());
        if (!Succeeded(executeRc)) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLExecute character roster");
            return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                "character roster query failed");
        }

        SQLINTEGER charNo = 0;
        SQLWCHAR name[41]{};
        SQLSMALLINT level = 0;
        SQLCHAR slot = 0;
        SQLWCHAR zone[17]{};
        SQLINTEGER x = 0;
        SQLINTEGER y = 0;
        SQLCHAR race = 0;
        SQLCHAR classId = 0;
        SQLCHAR gender = 0;
        SQLCHAR hair = 0;
        SQLCHAR hairColor = 0;
        SQLCHAR face = 0;
        std::array<SQLLEN, 13> indicators{};

        const auto bindColumn = [&](SQLUSMALLINT index, SQLSMALLINT type,
                                    SQLPOINTER value, SQLLEN bytes, SQLLEN* indicator) {
            return Succeeded(SQLBindCol(statement.get(), index, type, value, bytes, indicator));
        };

        if (!bindColumn(1, SQL_C_SLONG, &charNo, sizeof(charNo), &indicators[0]) ||
            !bindColumn(2, SQL_C_WCHAR, name, sizeof(name), &indicators[1]) ||
            !bindColumn(3, SQL_C_SSHORT, &level, sizeof(level), &indicators[2]) ||
            !bindColumn(4, SQL_C_UTINYINT, &slot, sizeof(slot), &indicators[3]) ||
            !bindColumn(5, SQL_C_WCHAR, zone, sizeof(zone), &indicators[4]) ||
            !bindColumn(6, SQL_C_SLONG, &x, sizeof(x), &indicators[5]) ||
            !bindColumn(7, SQL_C_SLONG, &y, sizeof(y), &indicators[6]) ||
            !bindColumn(8, SQL_C_UTINYINT, &race, sizeof(race), &indicators[7]) ||
            !bindColumn(9, SQL_C_UTINYINT, &classId, sizeof(classId), &indicators[8]) ||
            !bindColumn(10, SQL_C_UTINYINT, &gender, sizeof(gender), &indicators[9]) ||
            !bindColumn(11, SQL_C_UTINYINT, &hair, sizeof(hair), &indicators[10]) ||
            !bindColumn(12, SQL_C_UTINYINT, &hairColor, sizeof(hairColor), &indicators[11]) ||
            !bindColumn(13, SQL_C_UTINYINT, &face, sizeof(face), &indicators[12])) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLBindCol character roster");
            return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                "character roster column bind failed");
        }

        std::vector<Protocol::TW2012::AvatarInformation> avatars;
        avatars.reserve(5);
        for (;;) {
            const auto fetchRc = SQLFetch(statement.get());
            if (fetchRc == SQL_NO_DATA) break;
            if (!Succeeded(fetchRc)) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLFetch character roster");
                return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                    "character roster fetch failed");
            }

            for (const auto indicator : indicators) {
                if (indicator == SQL_NULL_DATA) {
                    return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                        "character roster contains NULL required data");
                }
            }
            if (charNo <= 0 || level < 0) {
                return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
                    "character roster contains invalid numeric data");
            }

            Protocol::TW2012::AvatarInformation avatar;
            avatar.charNo = charNo;
            avatar.name = FromSqlWide(name, std::size(name));
            avatar.level = static_cast<std::uint16_t>(level);
            avatar.slot = slot;
            avatar.loginZone = FromSqlWide(zone, std::size(zone));
            avatar.map = avatar.loginZone;
            avatar.x = x;
            avatar.y = y;
            avatar.race = race;
            avatar.classId = classId;
            avatar.gender = gender;
            avatar.hair = hair;
            avatar.hairColor = hairColor;
            avatar.face = face;
            avatars.push_back(std::move(avatar));
        }

        return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Success(
            std::move(avatars));
    } catch (const std::exception& ex) {
        if (diagnostics_) diagnostics_(std::string("ODBC roster exception: ") + ex.what());
        return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
            "character roster ODBC exception");
    } catch (...) {
        if (diagnostics_) diagnostics_("ODBC roster exception: unknown failure");
        return Result<std::vector<Protocol::TW2012::AvatarInformation>>::Failure(
            "character roster ODBC exception");
    }
}

CharacterCreateResult SqlServerCharacterRepository::Create(
    std::uint32_t accountId,
    std::uint8_t worldId,
    const Protocol::TW2012::AvatarCreateRequest& request) {
    std::scoped_lock lock(mutex_);

    if (accountId == 0 || accountId > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max())) {
        return {CharacterCreateStatus::Failed, 0};
    }
    if (!Protocol::TW2012::IsCreateClass(request.classId)) {
        return {CharacterCreateStatus::InvalidClass, 0};
    }

    try {
        ConnectionHandle connection(environment_.handle());
        const auto log = [this](SQLSMALLINT type, SQLHANDLE handle, std::string_view op) {
            LogDiagnostic(type, handle, op);
        };
        if (!Connect(connection.get(), connectionString_, log)) {
            return {CharacterCreateStatus::BackendUnavailable, 0};
        }

        StatementHandle statement(connection.get());
        auto callText = ToSqlWide(
            "{CALL World00_Character.dbo.p_Char_Create(?,?,?,?,?,?,?,?,?,?,?,?)}");
        if (!Succeeded(SQLPrepareW(statement.get(), callText.data(), SQL_NTS))) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLPrepareW p_Char_Create");
            return {CharacterCreateStatus::BackendUnavailable, 0};
        }

        std::int32_t userNo = static_cast<std::int32_t>(accountId);
        SQLCHAR createWorld = worldId;
        SQLCHAR adminLevel = 0;
        SQLCHAR slot = request.slot;
        auto name = ToSqlWide(request.name);
        SQLCHAR race = request.race;
        SQLCHAR classId = request.classId;
        SQLCHAR gender = request.gender;
        SQLCHAR hair = request.hair;
        SQLCHAR hairColor = request.hairColor;
        SQLCHAR face = request.face;
        std::int32_t charNo = 0;

        SQLLEN userNoIndicator = 0;
        SQLLEN createWorldIndicator = 0;
        SQLLEN adminLevelIndicator = 0;
        SQLLEN slotIndicator = 0;
        SQLLEN nameIndicator = SQL_NTS;
        SQLLEN raceIndicator = 0;
        SQLLEN classIndicator = 0;
        SQLLEN genderIndicator = 0;
        SQLLEN hairIndicator = 0;
        SQLLEN hairColorIndicator = 0;
        SQLLEN faceIndicator = 0;
        SQLLEN charNoIndicator = 0;

        auto bind = [&](SQLUSMALLINT index, SQLSMALLINT ioType,
                        SQLSMALLINT valueType, SQLSMALLINT parameterType,
                        SQLULEN columnSize, SQLPOINTER value, SQLLEN bufferLength,
                        SQLLEN* indicator) {
            return Succeeded(SQLBindParameter(
                statement.get(), index, ioType, valueType, parameterType,
                columnSize, 0, value, bufferLength, indicator));
        };

        const auto bindTiny = [&](SQLUSMALLINT index, SQLCHAR* value, SQLLEN* indicator) {
            return bind(index, SQL_PARAM_INPUT, SQL_C_UTINYINT, SQL_TINYINT,
                        0, value, sizeof(*value), indicator);
        };

        if (!bind(1, SQL_PARAM_INPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &userNo, sizeof(userNo), &userNoIndicator) ||
            !bindTiny(2, &createWorld, &createWorldIndicator) ||
            !bindTiny(3, &adminLevel, &adminLevelIndicator) ||
            !bindTiny(4, &slot, &slotIndicator) ||
            !bind(5, SQL_PARAM_INPUT, SQL_C_WCHAR, SQL_WVARCHAR,
                  40, name.data(), static_cast<SQLLEN>(name.size() * sizeof(SQLWCHAR)), &nameIndicator) ||
            !bindTiny(6, &race, &raceIndicator) ||
            !bindTiny(7, &classId, &classIndicator) ||
            !bindTiny(8, &gender, &genderIndicator) ||
            !bindTiny(9, &hair, &hairIndicator) ||
            !bindTiny(10, &hairColor, &hairColorIndicator) ||
            !bindTiny(11, &face, &faceIndicator) ||
            !bind(12, SQL_PARAM_OUTPUT, SQL_C_SLONG, SQL_INTEGER,
                  0, &charNo, sizeof(charNo), &charNoIndicator)) {
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLBindParameter p_Char_Create");
            return {CharacterCreateStatus::BackendUnavailable, 0};
        }

        const auto executeRc = SQLExecute(statement.get());
        if (!Succeeded(executeRc)) {
            const bool duplicate = HasDuplicateKeyDiagnostic(statement.get());
            LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLExecute p_Char_Create");
            return {duplicate ? CharacterCreateStatus::NameTaken
                              : CharacterCreateStatus::BackendUnavailable,
                    0};
        }

        for (;;) {
            const auto moreRc = SQLMoreResults(statement.get());
            if (moreRc == SQL_NO_DATA) break;
            if (!Succeeded(moreRc)) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLMoreResults p_Char_Create");
                return {CharacterCreateStatus::BackendUnavailable, 0};
            }
        }

        if (charNoIndicator == SQL_NULL_DATA) {
            if (diagnostics_) diagnostics_("p_Char_Create returned NULL @nCharNo");
            return {CharacterCreateStatus::BackendUnavailable, 0};
        }
        if (diagnostics_) {
            diagnostics_("p_Char_Create output @nCharNo=" + std::to_string(charNo));
        }
        return ClassifyCharacterCreateOutput(charNo);
    } catch (const std::exception& ex) {
        if (diagnostics_) diagnostics_(std::string("ODBC exception: ") + ex.what());
        return {CharacterCreateStatus::BackendUnavailable, 0};
    } catch (...) {
        if (diagnostics_) diagnostics_("ODBC exception: unknown failure");
        return {CharacterCreateStatus::BackendUnavailable, 0};
    }
}

}
