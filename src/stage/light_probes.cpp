#include "stagekit/stage/light_probes.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kHeaderSize = 28;
constexpr std::size_t kProbeSize = 28;

}  // namespace

Bytes ProbeGrid::write() const {
    Writer out;
    out.put<float>(spacing);
    out.put(shade);
    out.put<float>(ambient);
    out.put<float>(groundLight);
    out.put<std::uint32_t>(static_cast<std::uint32_t>(probes.size()));
    for (const LightProbe& probe : probes) {
        out.put(probe.position);
        out.put(probe.light);
        out.put<float>(probe.lamps);
    }
    return out.take();
}

ProbeGrid ProbeGrid::read(ByteView data) {
    const Reader in(data);
    ProbeGrid out{in.at<float>(0), in.vec3(4), in.at<float>(16), in.at<float>(20), {}};
    const auto count = in.at<std::uint32_t>(24);
    for (std::size_t index = 0; index < count; ++index) {
        const std::size_t at = kHeaderSize + index * kProbeSize;
        out.probes.push_back({in.vec3(at), in.vec3(at + 12), in.at<float>(at + 24)});
    }
    return out;
}

}  // namespace stagekit
