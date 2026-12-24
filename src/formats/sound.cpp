#include "stagekit/formats/sound.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace stagekit {
namespace {

constexpr std::string_view kStreamMagic = "STRM";
constexpr std::string_view kBlockMagic = "BLCK";
constexpr std::size_t kHeaderSize = 0x40;
constexpr std::size_t kBlockHeaderSize = 0x20;
constexpr std::size_t kBlockSize = 0x2760;
constexpr std::size_t kBlockFrames = kBlockSize / sizeof(std::int16_t);
constexpr std::uint16_t kLoops = 0xFFFF;
constexpr std::uint8_t kFullVolume = 0x7F;
constexpr unsigned kMostChannels = 2;
constexpr std::size_t kPacketSize = 9;

enum class Coding : std::uint8_t { Adpcm, Pcm16 };

constexpr std::array<std::array<int, 2>, 16> kPredictors{{
    {0, 0},
    {2048, 0},
    {0, 2048},
    {1024, 1024},
    {4096, -2048},
    {3584, -1536},
    {3072, -1024},
    {4608, -2560},
    {4200, -2248},
    {4800, -2300},
    {5120, -3072},
    {2048, -2048},
    {1024, -1024},
    {-1024, 1024},
    {-1024, 0},
    {-2048, 0},
}};

struct Channel {
    std::int16_t* out;
    std::size_t stride;
    std::size_t left;
    int last = 0;
    int before = 0;

    void put(int sample) {
        if (left == 0) {
            return;
        }
        *out = static_cast<std::int16_t>(sample);
        --left;
        if (left > 0) {
            out += stride;
        }
    }
};

void decodeAdpcm(ByteView in, Channel& channel) {
    for (; in.size() >= kPacketSize; in = in.subspan(kPacketSize)) {
        const int scale = 1 << (in[0] >> 4U);
        const auto& [first, second] = kPredictors[in[0] & 0x0FU];
        for (std::size_t nibble = 0; nibble < 2 * (kPacketSize - 1); ++nibble) {
            const unsigned byte = in[1 + nibble / 2];
            const int value = static_cast<int>(nibble % 2 == 0 ? byte >> 4U : byte & 0x0FU);
            const int step = value < 8 ? value : value - 16;
            const int guess = (first * channel.last + second * channel.before) >> 11;
            const int sample = std::clamp(guess + step * scale, -32768, 32767);
            channel.before = std::exchange(channel.last, sample);
            channel.put(sample);
        }
    }
}

void decodePcm(ByteView in, Channel& channel) {
    const Reader reader(in);
    for (std::size_t at = 0; at + 1 < in.size(); at += 2) {
        channel.put(reader.at<std::int16_t>(at));
    }
}

std::size_t decodeBlocks(const Reader& in, Coding coding, Sound& sound) {
    std::vector<Channel> channels;
    for (unsigned index = 0; index < sound.channels; ++index) {
        channels.push_back({&sound.samples[index], sound.channels, sound.frames()});
    }
    std::size_t at = kHeaderSize;
    while (channels.front().left > 0 && at + kBlockHeaderSize < in.size()) {
        const std::size_t size = in.at<std::uint32_t>(at + 4);
        at += kBlockHeaderSize;
        if (size == 0 || size * sound.channels > in.size() - at) {
            break;
        }
        for (Channel& channel : channels) {
            const ByteView block = in.slice(at, size);
            if (coding == Coding::Adpcm) {
                decodeAdpcm(block, channel);
            } else {
                decodePcm(block, channel);
            }
            at += size;
        }
    }
    return sound.frames() - channels.front().left;
}

void putLittle(Writer& out, std::uint32_t value, std::size_t size) {
    for (std::size_t byte = 0; byte < size; ++byte) {
        out.put<std::uint8_t>(value >> 8U * byte & 0xFFU);
    }
}

}  // namespace

Sound readStream(ByteView data) {
    const Reader in(data);
    if (!in.hasMagic(kStreamMagic)) {
        fail("this is not a music file of the game");
    }
    Sound out;
    const auto coding = static_cast<Coding>(in.at<std::uint8_t>(0x09));
    if (coding != Coding::Adpcm && coding != Coding::Pcm16) {
        fail("this music file is packed in an unknown way");
    }
    out.channels = in.at<std::uint16_t>(0x0C);
    out.rate = in.at<std::uint32_t>(0x10);
    if (out.channels == 0 || out.channels > kMostChannels || out.rate == 0) {
        fail("this music file has {} channels at {} Hz", out.channels, out.rate);
    }
    const std::size_t frames = in.at<std::uint32_t>(0x14);
    if (frames == 0 || frames > data.size() * 2) {
        fail("this music file says it holds {} samples", frames);
    }
    if (in.at<std::uint16_t>(0x0E) != 0) {
        out.loop = SoundLoop{in.at<std::uint32_t>(0x18), in.at<std::uint32_t>(0x1C)};
    }
    out.samples.resize(frames * out.channels);
    const std::size_t held = decodeBlocks(in, coding, out);
    if (held == 0) {
        fail("this music file holds no sound");
    }
    out.samples.resize(held * out.channels);
    if (out.loop) {
        out.loop->end = std::min(out.loop->end, held);
        if (out.loop->start >= out.loop->end) {
            out.loop.reset();
        }
    }
    return out;
}

Bytes writeStream(const Sound& sound) {
    const std::size_t frames = sound.frames();
    if (frames == 0) {
        fail("this sound is empty");
    }
    Writer out;
    out.putText(kStreamMagic);
    out.put<std::uint32_t>(0U);
    out.put<std::uint8_t>(0U);
    out.put(Coding::Pcm16);
    out.put<std::uint16_t>(16U);
    out.put<std::uint16_t>(sound.channels);
    out.put<std::uint16_t>(sound.loop ? kLoops : 0U);
    out.put<std::uint32_t>(sound.rate);
    out.put<std::uint32_t>(frames);
    const SoundLoop loop = sound.loop.value_or(SoundLoop{0, frames});
    out.put<std::uint32_t>(loop.start);
    out.put<std::uint32_t>(loop.end);
    out.put<std::uint32_t>(kBlockSize);
    out.fill(4);
    out.put<std::uint8_t>(kFullVolume);
    out.fill(kHeaderSize - out.size());
    for (std::size_t start = 0; start < frames; start += kBlockFrames) {
        const std::size_t count = std::min(kBlockFrames, frames - start);
        const std::size_t padded = (count + 15) / 16 * 16;
        out.putText(kBlockMagic);
        out.put<std::uint32_t>(padded * sizeof(std::int16_t));
        out.fill(kBlockHeaderSize - 8);
        for (unsigned channel = 0; channel < sound.channels; ++channel) {
            for (std::size_t frame = start; frame < start + count; ++frame) {
                out.put<std::int16_t>(sound.samples[frame * sound.channels + channel]);
            }
            out.fill((padded - count) * sizeof(std::int16_t));
        }
    }
    out.patch<std::uint32_t>(4, out.size() - kHeaderSize);
    return out.take();
}

Bytes writeWave(const Sound& sound) {
    const std::size_t size = sound.samples.size() * sizeof(std::int16_t);
    const unsigned frameSize = sound.channels * sizeof(std::int16_t);
    Writer out;
    out.putText("RIFF");
    putLittle(out, static_cast<std::uint32_t>(size + 36), 4);
    out.putText("WAVEfmt ");
    putLittle(out, 16, 4);
    putLittle(out, 1, 2);
    putLittle(out, sound.channels, 2);
    putLittle(out, sound.rate, 4);
    putLittle(out, sound.rate * frameSize, 4);
    putLittle(out, frameSize, 2);
    putLittle(out, 16, 2);
    out.putText("data");
    putLittle(out, static_cast<std::uint32_t>(size), 4);
    for (const std::int16_t sample : sound.samples) {
        putLittle(out, static_cast<std::uint16_t>(sample), 2);
    }
    return out.take();
}

}  // namespace stagekit
