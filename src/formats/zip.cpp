#include "stagekit/formats/zip.hpp"

#include <cstdint>

#include "utility/crc32.hpp"
#include "utility/little_endian.hpp"

namespace stagekit {
namespace {

constexpr std::uint32_t kEntryMagic = 0x04034B50;
constexpr std::uint32_t kListMagic = 0x02014B50;
constexpr std::uint32_t kEndMagic = 0x06054B50;
constexpr std::uint16_t kVersion = 20;
constexpr std::uint16_t kUtf8Names = 0x0800;
constexpr std::uint16_t kFirstDay = 1 << 5 | 1;

void putAbout(Writer& out, const std::string& name, ByteView data) {
    putLittle<std::uint16_t>(out, kVersion);
    putLittle<std::uint16_t>(out, kUtf8Names);
    putLittle<std::uint16_t>(out, 0);
    putLittle<std::uint16_t>(out, 0);
    putLittle<std::uint16_t>(out, kFirstDay);
    putLittle<std::uint32_t>(out, crc32(data));
    putLittle<std::uint32_t>(out, data.size());
    putLittle<std::uint32_t>(out, data.size());
    putLittle<std::uint16_t>(out, name.size());
    putLittle<std::uint16_t>(out, 0);
}

}  // namespace

Bytes writeZip(const std::map<std::string, Bytes>& files) {
    Writer out;
    Writer list;
    for (const auto& [name, data] : files) {
        const std::size_t start = out.size();
        putLittle<std::uint32_t>(out, kEntryMagic);
        putAbout(out, name, data);
        out.putText(name);
        out.putBytes(data);

        putLittle<std::uint32_t>(list, kListMagic);
        putLittle<std::uint16_t>(list, kVersion);
        putAbout(list, name, data);
        list.fill(10);
        putLittle<std::uint32_t>(list, start);
        list.putText(name);
    }
    const std::size_t listStart = out.size();
    out.putBytes(list.view());
    putLittle<std::uint32_t>(out, kEndMagic);
    out.fill(4);
    putLittle<std::uint16_t>(out, files.size());
    putLittle<std::uint16_t>(out, files.size());
    putLittle<std::uint32_t>(out, list.size());
    putLittle<std::uint32_t>(out, listStart);
    out.fill(2);
    return out.take();
}

}  // namespace stagekit
