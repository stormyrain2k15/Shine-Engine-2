#pragma once

#include "Persistence/OdbcEnvironment.h"
#include "TW2012/CharacterService/CharacterRepository.h"

#include <functional>
#include <mutex>
#include <string>
#include <string_view>

namespace Shine::TW2012::CharacterService {

class SqlServerCharacterRepository final : public ICharacterRepository {
public:
    using DiagnosticSink = std::function<void(const std::string&)>;

    explicit SqlServerCharacterRepository(
        std::string connectionString,
        DiagnosticSink diagnostics = {});

    Result<std::vector<Protocol::TW2012::AvatarInformation>> List(
        std::uint32_t accountId) override;

    std::int32_t Create(
        std::uint32_t accountId,
        std::uint8_t worldId,
        std::uint8_t adminLevel,
        const Protocol::TW2012::AvatarCreateRequest& request) override;

    Result<Protocol::TW2012::CharacterStateData> LoadState(
        std::int32_t charNo) override;

    ItemRelocateStatus RelocateItem(
        const DurableItemRelocateRequest& request) override;

private:
    void LogDiagnostic(
        SQLSMALLINT handleType,
        SQLHANDLE handle,
        std::string_view operation) const;

    Persistence::OdbcEnvironment environment_;
    std::string connectionString_;
    DiagnosticSink diagnostics_;
    std::mutex mutex_;
};

}
