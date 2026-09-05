#pragma once

#include "Common/Bytes.h"

namespace Shine::Net {

class IConnection {
public:
    virtual ~IConnection() = default;
    virtual void Send(ByteView bytes) = 0;
    virtual void Close() = 0;
};

}
