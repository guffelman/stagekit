#include "stagekit/import/sound.hpp"

#define MA_NO_DEVICE_IO
#define MA_NO_ENCODING
#define MA_NO_ENGINE
#define MA_NO_GENERATION
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MINIAUDIO_IMPLEMENTATION
#define NOMINMAX
#include <miniaudio.h>

#include <algorithm>
#include <string>

#include "stagekit/utility/files.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kChunk = 65536;
constexpr float kLongest = 30 * 60;

struct Source {
    ByteView data;
    std::size_t at = 0;
};

ma_result readSource(ma_decoder* decoder, void* out, std::size_t wanted, std::size_t* read) {
    Source& source = *static_cast<Source*>(decoder->pUserData);
    *read = std::min(wanted, source.data.size() - source.at);
    std::copy_n(source.data.begin() + static_cast<std::ptrdiff_t>(source.at), *read,
                static_cast<std::uint8_t*>(out));
    source.at += *read;
    return *read == 0 && wanted > 0 ? MA_AT_END : MA_SUCCESS;
}

ma_result seekSource(ma_decoder* decoder, ma_int64 offset, ma_seek_origin origin) {
    Source& source = *static_cast<Source*>(decoder->pUserData);
    const auto size = static_cast<ma_int64>(source.data.size());
    ma_int64 start = 0;
    if (origin == ma_seek_origin_current) {
        start = static_cast<ma_int64>(source.at);
    } else if (origin == ma_seek_origin_end) {
        start = size;
    }
    if (offset < -start || offset > size - start) {
        return MA_BAD_SEEK;
    }
    source.at = static_cast<std::size_t>(start + offset);
    return MA_SUCCESS;
}

class Decoder {
public:
    Decoder(ByteView data, const Sound& as) : source_{data} {
        const ma_decoder_config config =
            ma_decoder_config_init(ma_format_s16, as.channels, as.rate);
        opened_ = ma_decoder_init(readSource, seekSource, &source_, &config, &decoder_);
    }
    ~Decoder() {
        if (isOpen()) {
            ma_decoder_uninit(&decoder_);
        }
    }
    Decoder(const Decoder&) = delete;
    Decoder& operator=(const Decoder&) = delete;

    [[nodiscard]] bool isOpen() const { return opened_ == MA_SUCCESS; }

    bool readInto(Sound& sound) {
        const std::size_t before = sound.samples.size();
        sound.samples.resize(before + kChunk * sound.channels);
        ma_uint64 read = 0;
        const ma_result result =
            ma_decoder_read_pcm_frames(&decoder_, &sound.samples[before], kChunk, &read);
        sound.samples.resize(before + read * sound.channels);
        if (result != MA_SUCCESS && result != MA_AT_END) {
            fail("{}", ma_result_description(result));
        }
        return result == MA_SUCCESS;
    }

private:
    Source source_;
    ma_decoder decoder_{};
    ma_result opened_;
};

}  // namespace

Sound readSound(const std::filesystem::path& file) {
    const std::string name = file.filename().string();
    const Bytes data = readFile(file);
    Sound out;
    Decoder decoder(data, out);
    if (!decoder.isOpen()) {
        fail("{} is not a .wav, .mp3 or .flac file", name);
    }
    while (decoder.readInto(out)) {
        if (out.seconds() > kLongest) {
            fail("{} is longer than {} minutes", name, kLongest / 60);
        }
    }
    if (out.samples.empty()) {
        fail("{} holds no sound", name);
    }
    return out;
}

}  // namespace stagekit
