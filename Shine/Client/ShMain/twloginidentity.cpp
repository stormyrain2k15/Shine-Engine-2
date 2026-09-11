#include "twloginidentity.h"

#include "Protocol/TW2012/LoginPackets.h"

#include <utility>

Shine::Result<TwLoginIdentity> BuildTwLoginIdentity(const LaunchOptions& options) {
    using namespace Shine::Protocol::TW2012;

    if (options.loginHost.empty()) {
        return Shine::Result<TwLoginIdentity>::Failure(
            "TW2012 login identity requires a login host");
    }
    if (options.username.empty()) {
        return Shine::Result<TwLoginIdentity>::Failure(
            "TW2012 login identity requires a launcher username");
    }
    if (options.loginHost.size() > kUsernameWidth) {
        return Shine::Result<TwLoginIdentity>::Failure(
            "TW2012 login host exceeds first 36-byte compatibility field");
    }
    if (options.username.size() > kUidWidth) {
        return Shine::Result<TwLoginIdentity>::Failure(
            "TW2012 launcher username exceeds 20-byte compatibility field");
    }

    TwLoginIdentity identity;
    identity.username = options.loginHost;
    identity.serial = "-u";
    identity.uid = options.username;
    identity.sid.clear();
    return Shine::Result<TwLoginIdentity>::Success(std::move(identity));
}
