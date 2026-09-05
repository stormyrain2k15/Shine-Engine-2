#pragma once

#include "Net/IConnection.h"

#include <vector>

namespace Shine::TW2012::Tests {
class FakeConnection final : public Net::IConnection {
public:
    void Send(ByteView bytes) override { sent.emplace_back(bytes.begin(), bytes.end()); }
    void Close() override { closed = true; }

    std::vector<ByteVector> sent;
    bool closed{false};
};
}
