#include "loginworldnetframework.h"

#include <cassert>
#include <cstdint>
#include <string>

int main() {
    WorldTransfer transfer{};
    transfer.status = 2;
    transfer.host = "127.0.0.1";
    transfer.port = 9110;
    transfer.validation[0] = static_cast<Shine::Byte>(0x5A);

    LoginWorldNetFrameWork framework(transfer);

    assert(framework.transfer().status == transfer.status);
    assert(framework.transfer().host == transfer.host);
    assert(framework.transfer().port == transfer.port);
    assert(framework.transfer().validation == transfer.validation);
    return 0;
}
