#include "Net/WinSockRuntime.h"

#include <winsock2.h>

#include <stdexcept>
#include <string>

namespace Shine::Net {

WinSockRuntime::WinSockRuntime() {
    WSADATA data{};
    const int rc = WSAStartup(MAKEWORD(2, 2), &data);
    if (rc != 0) throw std::runtime_error("WSAStartup failed: " + std::to_string(rc));
    if (LOBYTE(data.wVersion) != 2 || HIBYTE(data.wVersion) != 2) {
        WSACleanup();
        throw std::runtime_error("Winsock 2.2 is unavailable");
    }
}

WinSockRuntime::~WinSockRuntime() {
    WSACleanup();
}

}
