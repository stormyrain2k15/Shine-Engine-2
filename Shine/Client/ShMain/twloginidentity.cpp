#include "twloginidentity.h"

#include <utility>

Shine::Result<Shine::Protocol::TW2012::TwLoginIdentity> BuildTwLoginIdentity(
    const LaunchOptions& options) {
    using Shine::Protocol::TW2012::TwLoginIdentity;
    using Shine::Protocol::TW2012::kUidWidth;
    using Shine::Protocol::TW2012::kUsernameWidth;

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
