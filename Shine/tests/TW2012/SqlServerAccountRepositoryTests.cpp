#include "TestSupport.h"
#include "TW2012/Login/SqlServerAccountRepository.h"

#include <stdexcept>
#include <string>
#include <vector>

int main() {
    using namespace Shine::TW2012::Login;

    CHECK(ClassifyLoginOutputs(-1, 0, 1).status == AuthStatus::Rejected);
    CHECK(ClassifyLoginOutputs(6, 1, 1).status == AuthStatus::Blocked);
    CHECK(ClassifyLoginOutputs(6, 0, 0).status == AuthStatus::LoginDisabled);
    const auto accepted = ClassifyLoginOutputs(6, 0, 1);
    CHECK(accepted.status == AuthStatus::Accepted);
    CHECK(accepted.accountId == 6);

    CHECK(IsSafeProcedureName("dbo.usp_User_loginGame"));
    CHECK(IsSafeProcedureName("[dbo].[usp_User_loginGame_US]"));
    CHECK(!IsSafeProcedureName("dbo.usp_User_loginGame;DROP TABLE tUser"));
    CHECK(!IsSafeProcedureName(""));
    CHECK(kAraLoginProcedureName == "dbo.usp_User_loginGame_AR");

    bool rejected = false;
    try {
        SqlServerAccountRepository repo("Driver={ODBC Driver 18 for SQL Server};Server=localhost;", "dbo.bad;proc");
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);

    {
        std::vector<std::string> diagnostics;
        SqlServerAccountRepository repo(
            "Driver={__ShineMissingDriver__};Server=localhost;Pwd=must-not-appear;",
            "dbo.usp_User_loginGame",
            [&](const std::string& line) { diagnostics.push_back(line); });
        const auto result = repo.Authenticate(
            Shine::Protocol::TW2012::TwLoginIdentity{"test", "test", "", ""});
        CHECK(result.status == AuthStatus::BackendUnavailable);
        CHECK(!diagnostics.empty());
        std::string joined;
        for (const auto& line : diagnostics) joined += line + '\n';
        CHECK(joined.find("SQLDriverConnectW") != std::string::npos);
        CHECK(joined.find("SQLSTATE=") != std::string::npos);
        CHECK(joined.find("must-not-appear") == std::string::npos);
    }

    return FinishTests("TW2012SqlServerAccountRepositoryTests");
}
