#pragma once
#include "Net/IConnection.h"
#include <vector>

struct FakeConnection : Shine::Net::IConnection {
    std::vector<Shine::ByteVector> sent;
    bool closed = false;

    void Send(Shine::ByteView bytes) override { sent.emplace_back(bytes.begin(), bytes.end()); }
    void Close() override { closed = true; }
};
