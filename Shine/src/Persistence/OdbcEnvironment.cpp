#include "Persistence/OdbcEnvironment.h"

#include <sqlext.h>
#include <stdexcept>
#include <utility>

namespace Shine::Persistence {
namespace {
bool Succeeded(SQLRETURN rc) noexcept {
    return rc == SQL_SUCCESS || rc == SQL_SUCCESS_WITH_INFO;
}
}

OdbcEnvironment::OdbcEnvironment() {
    if (!Succeeded(SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &handle_))) {
        throw std::runtime_error("SQLAllocHandle(SQL_HANDLE_ENV) failed");
    }

    const auto rc = SQLSetEnvAttr(
        handle_, SQL_ATTR_ODBC_VERSION,
        reinterpret_cast<SQLPOINTER>(SQL_OV_ODBC3), 0);
    if (!Succeeded(rc)) {
        SQLFreeHandle(SQL_HANDLE_ENV, handle_);
        handle_ = SQL_NULL_HENV;
        throw std::runtime_error("SQLSetEnvAttr(SQL_OV_ODBC3) failed");
    }
}

OdbcEnvironment::~OdbcEnvironment() {
    if (handle_ != SQL_NULL_HENV) {
        SQLFreeHandle(SQL_HANDLE_ENV, handle_);
    }
}

OdbcEnvironment::OdbcEnvironment(OdbcEnvironment&& other) noexcept
    : handle_(std::exchange(other.handle_, static_cast<SQLHENV>(nullptr))) {}

OdbcEnvironment& OdbcEnvironment::operator=(OdbcEnvironment&& other) noexcept {
    if (this == &other) return *this;
    if (handle_ != SQL_NULL_HENV) SQLFreeHandle(SQL_HANDLE_ENV, handle_);
    handle_ = std::exchange(other.handle_, static_cast<SQLHENV>(nullptr));
    return *this;
}

}
