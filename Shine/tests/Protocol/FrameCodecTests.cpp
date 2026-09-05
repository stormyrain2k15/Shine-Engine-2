#include "TestSupport.h"
#include "Protocol/FrameCodec.h"

#include <cstdint>

using namespace Shine;
using namespace Shine::Protocol;

int main() {
    {
        Frame frame{0x0C01, ByteVector{0xAA, 0xBB}};
        auto encoded = EncodeFrame(frame);
        CHECK(encoded.ok());
        if (encoded.ok()) {
            const ByteVector expected{0x04, 0x01, 0x0C, 0xAA, 0xBB};
            CHECK(encoded.value() == expected);
            auto decoded = DecodeFrame(encoded.value());
            CHECK(decoded.ok());
            if (decoded.ok()) {
                CHECK(decoded.value().opcode == 0x0C01);
                CHECK(decoded.value().payload == ByteVector{0xAA, 0xBB});
            }
        }
    }

    {
        Frame frame{0x0C3D, ByteVector(254, 0x5A)};
        auto encoded = EncodeFrame(frame);
        CHECK(encoded.ok());
        if (encoded.ok()) {
            CHECK(encoded.value().size() == 259);
            CHECK(encoded.value()[0] == 0x00);
            CHECK(encoded.value()[1] == 0x00);
            CHECK(encoded.value()[2] == 0x01);
            CHECK(encoded.value()[3] == 0x3D);
            CHECK(encoded.value()[4] == 0x0C);
        }
    }

    {
        Frame frame{0x0C3D, ByteVector(253, 0x5A)};
        auto encoded = EncodeFrame(frame);
        CHECK(encoded.ok());
        if (encoded.ok()) {
            CHECK(encoded.value().size() == 256);
            CHECK(encoded.value()[0] == 0xFF);
        }
    }

    {
        ByteVector partial{0x04, 0x01};
        auto probe = ProbeFrame(partial);
        CHECK(probe.status == FrameProbeStatus::NeedMore);
        CHECK(probe.totalBytes == 5);
    }

    {
        ByteVector partialExtended{0x00, 0x04};
        auto probe = ProbeFrame(partialExtended);
        CHECK(probe.status == FrameProbeStatus::NeedMore);
        CHECK(probe.totalBytes == 0);
    }

    {
        ByteVector bad{0x01, 0x00};
        auto probe = ProbeFrame(bad);
        CHECK(probe.status == FrameProbeStatus::Invalid);
        auto decoded = DecodeFrame(bad);
        CHECK(!decoded.ok());
    }

    {
        ByteVector tooLargePayload(65534, 0x11);
        auto encoded = EncodeFrame(Frame{0x0C01, std::move(tooLargePayload)});
        CHECK(!encoded.ok());
    }

    return FinishTests("FrameCodecTests");
}
