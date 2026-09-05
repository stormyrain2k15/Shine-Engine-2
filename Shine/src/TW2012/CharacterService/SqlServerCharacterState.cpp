#include "TW2012/CharacterService/SqlServerCharacterRepository.h"
#include "TW2012/CharacterService/CharacterStateSqlContract.h"

#include <sqlext.h>

#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

namespace Shine::TW2012::CharacterService {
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

template <std::size_t N>
bool CopyFixedAscii(
    const SQLWCHAR* source,
    std::size_t sourceCapacity,
    std::array<Byte, N>& target) {
    target.fill(0);
    std::size_t i = 0;
    for (; i < sourceCapacity && source[i] != 0; ++i) {
        const auto ch = static_cast<unsigned long>(source[i]);
        if (ch > 0x7F) return false;
        if (i < N) target[i] = static_cast<Byte>(ch);
    }
    return true;
}

bool GetRequired(
    SQLHSTMT statement,
    SQLUSMALLINT column,
    SQLSMALLINT cType,
    SQLPOINTER value,
    SQLLEN bytes,
    SQLLEN& indicator) {
    indicator = 0;
    const auto rc = SQLGetData(statement, column, cType, value, bytes, &indicator);
    return Succeeded(rc) && indicator != SQL_NULL_DATA;
}

} // namespace

Result<Protocol::TW2012::CharacterStateData>
SqlServerCharacterRepository::LoadState(std::int32_t charNo) {
    using namespace Protocol::TW2012;
    namespace Columns = CharacterStateSql;

    std::scoped_lock lock(mutex_);
    if (charNo <= 0) {
        return Result<CharacterStateData>::Failure("invalid charNo for character-state load");
    }

    try {
        ConnectionHandle connection(environment_.handle());
        SQLSetConnectAttr(
            connection.get(),
            SQL_LOGIN_TIMEOUT,
            reinterpret_cast<SQLPOINTER>(3),
            0);

        auto connectionString = ToSqlWide(connectionString_);
        SQLWCHAR outConnection[1024]{};
        SQLSMALLINT outLength = 0;
        const auto connectRc = SQLDriverConnectW(
            connection.get(),
            nullptr,
            connectionString.data(),
            SQL_NTS,
            outConnection,
            static_cast<SQLSMALLINT>(std::size(outConnection)),
            &outLength,
            SQL_DRIVER_NOPROMPT);
        if (!Succeeded(connectRc)) {
            LogDiagnostic(SQL_HANDLE_DBC, connection.get(), "SQLDriverConnectW character state");
            return Result<CharacterStateData>::Failure("character-state database connection failed");
        }

        CharacterStateData state;
        state.base.characterRegistrationNumber = static_cast<std::uint32_t>(charNo);

        {
            StatementHandle statement(connection.get());
            auto query = ToSqlWide("{CALL p_Char_GetAllData(?)}");
            if (!Succeeded(SQLPrepareW(statement.get(), query.data(), SQL_NTS))) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLPrepareW p_Char_GetAllData");
                return Result<CharacterStateData>::Failure("p_Char_GetAllData prepare failed");
            }

            SQLINTEGER inputCharNo = charNo;
            SQLLEN inputIndicator = 0;
            if (!Succeeded(SQLBindParameter(
                    statement.get(), 1, SQL_PARAM_INPUT,
                    SQL_C_SLONG, SQL_INTEGER, 0, 0,
                    &inputCharNo, sizeof(inputCharNo), &inputIndicator))) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLBindParameter p_Char_GetAllData");
                return Result<CharacterStateData>::Failure("p_Char_GetAllData bind failed");
            }
            if (!Succeeded(SQLExecute(statement.get()))) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLExecute p_Char_GetAllData");
                return Result<CharacterStateData>::Failure("p_Char_GetAllData execute failed");
            }
            const auto fetchRc = SQLFetch(statement.get());
            if (fetchRc == SQL_NO_DATA) {
                return Result<CharacterStateData>::Failure("p_Char_GetAllData returned no character row");
            }
            if (!Succeeded(fetchRc)) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLFetch p_Char_GetAllData");
                return Result<CharacterStateData>::Failure("p_Char_GetAllData fetch failed");
            }

            SQLLEN indicator = 0;
            SQLINTEGER auxiliary = 0;
            SQLCHAR slot = 0;
            SQLWCHAR charId[41]{};
            SQLCHAR level = 0;
            SQLUBIGINT experience = 0;
            SQLUSMALLINT currentHp = 0;
            SQLUSMALLINT currentSp = 0;
            SQLUINTEGER legacyField = 0;
            SQLUSMALLINT hpStone = 0;
            SQLUSMALLINT spStone = 0;
            SQLUSMALLINT powerStone = 0;
            SQLUSMALLINT guardStone = 0;
            SQLUBIGINT cen = 0;
            SQLUINTEGER fame = 0;
            SQLUINTEGER flags = 0;
            SQLCHAR adminLevel = 0;
            SQLWCHAR currentMap[41]{};
            SQLUINTEGER x = 0;
            SQLUINTEGER y = 0;
            SQLCHAR direction = 0;
            SQLUSMALLINT prisonMinutes = 0;
            SQLUINTEGER pkCount = 0;
            SQLCHAR pkYellowTime = 0;
            std::array<SQLCHAR, 6> stats{};

            const auto required = [&](SQLUSMALLINT column, SQLSMALLINT type,
                                      SQLPOINTER value, SQLLEN bytes) {
                if (GetRequired(statement.get(), column, type, value, bytes, indicator)) return true;
                LogDiagnostic(
                    SQL_HANDLE_STMT,
                    statement.get(),
                    "SQLGetData p_Char_GetAllData column=" + std::to_string(column));
                return false;
            };

            // The original 2012 Character service reads p_Char_GetAllData by
            // ordinal. In particular, ordinal 2 is slot and ordinal 3 is the
            // character ID string. Reversing those two makes ODBC try to cast
            // the character name to UTINYINT (SQLSTATE 22018).
            if (!required(Columns::kAuxiliary, SQL_C_SLONG, &auxiliary, sizeof(auxiliary)) ||
                !required(Columns::kSlot, SQL_C_UTINYINT, &slot, sizeof(slot)) ||
                !required(Columns::kCharacterId, SQL_C_WCHAR, charId, sizeof(charId)) ||
                !required(Columns::kLevel, SQL_C_UTINYINT, &level, sizeof(level)) ||
                !required(Columns::kExperience, SQL_C_UBIGINT, &experience, sizeof(experience)) ||
                !required(Columns::kCurrentHp, SQL_C_USHORT, &currentHp, sizeof(currentHp)) ||
                !required(Columns::kCurrentSp, SQL_C_USHORT, &currentSp, sizeof(currentSp)) ||
                !required(Columns::kLegacyField, SQL_C_ULONG, &legacyField, sizeof(legacyField)) ||
                !required(Columns::kHpStone, SQL_C_USHORT, &hpStone, sizeof(hpStone)) ||
                !required(Columns::kSpStone, SQL_C_USHORT, &spStone, sizeof(spStone)) ||
                !required(Columns::kPowerStone, SQL_C_USHORT, &powerStone, sizeof(powerStone)) ||
                !required(Columns::kGuardStone, SQL_C_USHORT, &guardStone, sizeof(guardStone)) ||
                !required(Columns::kCen, SQL_C_UBIGINT, &cen, sizeof(cen)) ||
                !required(Columns::kFame, SQL_C_ULONG, &fame, sizeof(fame)) ||
                !required(Columns::kFlags, SQL_C_ULONG, &flags, sizeof(flags)) ||
                !required(Columns::kAdminLevel, SQL_C_UTINYINT, &adminLevel, sizeof(adminLevel)) ||
                !required(Columns::kCurrentMap, SQL_C_WCHAR, currentMap, sizeof(currentMap)) ||
                !required(Columns::kX, SQL_C_ULONG, &x, sizeof(x)) ||
                !required(Columns::kY, SQL_C_ULONG, &y, sizeof(y)) ||
                !required(Columns::kDirection, SQL_C_UTINYINT, &direction, sizeof(direction)) ||
                !required(Columns::kPrisonMinutes, SQL_C_USHORT, &prisonMinutes, sizeof(prisonMinutes)) ||
                !required(Columns::kPkCount, SQL_C_ULONG, &pkCount, sizeof(pkCount)) ||
                !required(Columns::kPkYellowTime, SQL_C_UTINYINT, &pkYellowTime, sizeof(pkYellowTime))) {
                return Result<CharacterStateData>::Failure("p_Char_GetAllData returned invalid required data");
            }

            const std::array<SQLUSMALLINT, 6> statColumns{
                Columns::kStrength,
                Columns::kConstitute,
                Columns::kDexterity,
                Columns::kIntelligence,
                Columns::kMentalPower,
                Columns::kRedistributePoint,
            };
            for (std::size_t i = 0; i < stats.size(); ++i) {
                if (!required(statColumns[i], SQL_C_UTINYINT, &stats[i], sizeof(stats[i]))) {
                    return Result<CharacterStateData>::Failure("p_Char_GetAllData returned invalid stat data");
                }
            }

            if (!CopyFixedAscii(charId, std::size(charId), state.base.characterId) ||
                !CopyFixedAscii(currentMap, std::size(currentMap), state.base.currentMap)) {
                return Result<CharacterStateData>::Failure("p_Char_GetAllData returned non-ASCII text");
            }

            state.base.slot = slot;
            state.base.level = level;
            state.base.experience = static_cast<std::uint64_t>(experience);
            state.base.currentPowerStone = powerStone;
            state.base.currentGuardStone = guardStone;
            state.base.currentHpStone = hpStone;
            state.base.currentSpStone = spStone;
            state.base.currentHp = currentHp;
            state.base.currentSp = currentSp;
            state.base.fame = fame;
            state.base.cen = static_cast<std::uint64_t>(cen);
            state.base.x = x;
            state.base.y = y;
            state.base.direction = direction;
            state.base.strength = stats[0];
            state.base.constitute = stats[1];
            state.base.dexterity = stats[2];
            state.base.intelligence = stats[3];
            state.base.mentalPower = stats[4];
            state.base.redistributePoint = stats[5];
            state.base.pkYellowTime = pkYellowTime;
            state.base.pkCount = pkCount;
            state.base.prisonMinutes = prisonMinutes;
            state.base.adminLevel = adminLevel;
            state.base.flags = flags;
        }

        {
            StatementHandle statement(connection.get());
            auto query = ToSqlWide("{CALL p_Char_GetShape( ? )}");
            if (!Succeeded(SQLPrepareW(statement.get(), query.data(), SQL_NTS))) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLPrepareW p_Char_GetShape");
                return Result<CharacterStateData>::Failure("p_Char_GetShape prepare failed");
            }
            SQLINTEGER inputCharNo = charNo;
            SQLLEN inputIndicator = 0;
            if (!Succeeded(SQLBindParameter(
                    statement.get(), 1, SQL_PARAM_INPUT,
                    SQL_C_SLONG, SQL_INTEGER, 0, 0,
                    &inputCharNo, sizeof(inputCharNo), &inputIndicator))) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLBindParameter p_Char_GetShape");
                return Result<CharacterStateData>::Failure("p_Char_GetShape bind failed");
            }
            if (!Succeeded(SQLExecute(statement.get()))) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLExecute p_Char_GetShape");
                return Result<CharacterStateData>::Failure("p_Char_GetShape execute failed");
            }
            const auto fetchRc = SQLFetch(statement.get());
            if (fetchRc == SQL_NO_DATA) {
                return Result<CharacterStateData>::Failure("p_Char_GetShape returned no row");
            }
            if (!Succeeded(fetchRc)) {
                LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLFetch p_Char_GetShape");
                return Result<CharacterStateData>::Failure("p_Char_GetShape fetch failed");
            }

            std::array<SQLCHAR, 6> shape{};
            SQLLEN indicator = 0;
            for (SQLUSMALLINT i = 0; i < shape.size(); ++i) {
                if (!GetRequired(statement.get(), static_cast<SQLUSMALLINT>(1 + i),
                                 SQL_C_UTINYINT, &shape[i], sizeof(shape[i]), indicator)) {
                    LogDiagnostic(SQL_HANDLE_STMT, statement.get(), "SQLGetData p_Char_GetShape");
                    return Result<CharacterStateData>::Failure("p_Char_GetShape returned invalid required data");
                }
            }
            if (shape[0] > 3 || shape[1] > 31 || shape[2] > 1) {
                return Result<CharacterStateData>::Failure("p_Char_GetShape returned invalid race/class/gender");
            }
            state.shape.race = shape[0];
            state.shape.classId = shape[1];
            state.shape.gender = shape[2];
            state.shape.hairType = shape[3];
            state.shape.hairColor = shape[4];
            state.shape.faceShape = shape[5];
        }

        return Result<CharacterStateData>::Success(state);
    } catch (const std::exception& ex) {
        if (diagnostics_) diagnostics_(std::string("ODBC character-state exception: ") + ex.what());
        return Result<CharacterStateData>::Failure("character-state ODBC exception");
    } catch (...) {
        if (diagnostics_) diagnostics_("ODBC character-state exception: unknown failure");
        return Result<CharacterStateData>::Failure("character-state ODBC exception");
    }
}

} // namespace Shine::TW2012::CharacterService
