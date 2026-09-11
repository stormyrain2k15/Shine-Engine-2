#pragma once

#include "accountframework.h"

class LoginWorldNetFrameWork {
public:
    explicit LoginWorldNetFrameWork(const WorldTransfer& transfer)
        : transfer_(transfer) {}

    [[nodiscard]] const WorldTransfer& transfer() const noexcept {
        return transfer_;
    }

private:
    WorldTransfer transfer_;
};
