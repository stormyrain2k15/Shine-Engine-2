#include "TestSupport.h"
#include "Persistence/SqlServerAccountRepository.h"

#include <cstdlib>
#include <iostream>
#include <string>

using namespace Shine::Login;
using namespace Shine::Persistence;
using namespace Shine::Protocol::TW2012;

int main() {
    {
        CHECK(ClassifyLoginOutputs(-1, 0, 1).status == AuthStatus::Rejected);
        CHECK(ClassifyLoginOutputs(42, 1, 1).status == AuthStatus::Blocked);
        CHECK(ClassifyLoginOutputs(42, 0, 0).status == AuthStatus::LoginDisabled);
        auto accepted = ClassifyLoginOutputs(42, 0, 1);
        CHECK(accepted.status == AuthStatus::Accepted);
        CHECK(accepted.accountId == 42);
    }

    {
        SqlServerAccountRepository repo(
            "Driver={__SHINE_MISSING_DRIVER__};Server=127.0.0.1;Connection Timeout=1;");
        TwLoginIdentity identity{"user", "serial", "uid", "sid"};
        const auto result = repo.AuthenticateTwSession(identity);
        CHECK(result.status == AuthStatus::BackendUnavailable);
    }

    const char* connection = std::getenv("SHINE_SQL_CONNECTION");
    const char* user = std::getenv("SHINE_SQL_TEST_USER");
    const char* serial = std::getenv("SHINE_SQL_TEST_SERIAL");
    if (connection && *connection && user && *user && serial && *serial) {
        SqlServerAccountRepository repo(connection);
        TwLoginIdentity identity{user, serial, "integration", "test"};
        const auto result = repo.AuthenticateTwSession(identity);
        CHECK(result.status != AuthStatus::BackendUnavailable);
        std::cout << "SQL integration auth status=" << static_cast<int>(result.status) << "\n";
    } else {
        std::cout << "SQL integration case skipped; set SHINE_SQL_CONNECTION, SHINE_SQL_TEST_USER, SHINE_SQL_TEST_SERIAL\n";
    }

    return FinishTests("SqlServerAccountRepositoryTests");
}
