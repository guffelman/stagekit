#include "stagekit/formats/message.hpp"

#include <algorithm>
#include <string_view>

namespace stagekit {
namespace {

constexpr std::uint16_t kSortedIds = 0x1000;
constexpr std::string_view kMagic = "MESGbmg1";
constexpr std::size_t kFileHeader = 0x20;
constexpr std::size_t kBlockHeader = 0x10;
constexpr std::size_t kTextHeader = 8;
constexpr std::size_t kEntrySize = 0x14;
constexpr std::size_t kNodeSize = 8;
constexpr std::size_t kFlowSize = 8;
constexpr std::uint8_t kLatin = 1;
constexpr std::uint8_t kTagStart = 0x1A;

using Blocks = std::map<std::string, Reader, std::less<>>;

Blocks readBlocks(const Reader& file) {
    Blocks out;
    std::size_t at = kFileHeader;
    for (std::uint32_t left = file.at<std::uint32_t>(0xC); left > 0; --left) {
        const auto size = std::min<std::size_t>(file.at<std::uint32_t>(at + 4), file.size() - at);
        if (size < kTextHeader) {
            fail("the message file has a block without contents");
        }
        out.emplace(file.text(at, 4), file.slice(at, size));
        at += size;
    }
    return out;
}

const Reader& need(const Blocks& blocks, std::string_view tag) {
    const auto found = blocks.find(tag);
    if (found == blocks.end()) {
        fail("the message file has no {} block", tag);
    }
    return found->second;
}

std::string readText(const Reader& texts, std::size_t start) {
    std::size_t end = start;
    while (const auto letter = texts.at<std::uint8_t>(end)) {
        const std::size_t step = letter == kTagStart ? texts.at<std::uint8_t>(end + 1) : 1;
        if (step == 0) {
            fail("the message at {} has a tag without a size", start);
        }
        end += step;
    }
    const ByteView bytes = texts.slice(start, end - start);
    return {bytes.begin(), bytes.end()};
}

MessageText readMessage(const Reader& entry, const Reader& texts) {
    const auto byte = [&](std::size_t at) { return entry.at<std::uint8_t>(at); };
    return {.id = entry.at<std::uint16_t>(4),
            .flag = entry.at<std::uint16_t>(6),
            .voice = byte(8),
            .window = byte(9),
            .reveal = byte(10),
            .place = byte(11),
            .item = byte(12),
            .align = byte(13),
            .mood = byte(14),
            .camera = byte(15),
            .motion = byte(16),
            .face = byte(17),
            .lines = byte(18),
            .unused = byte(19),
            .text = readText(texts, kTextHeader + entry.at<std::uint32_t>(0))};
}

void writeMessage(Writer& out, const MessageText& message, std::size_t textAt) {
    out.put<std::uint32_t>(textAt);
    out.put<std::uint16_t>(message.id);
    out.put<std::uint16_t>(message.flag);
    for (const std::uint8_t value : {message.voice, message.window, message.reveal, message.place,
                                     message.item, message.align, message.mood, message.camera,
                                     message.motion, message.face, message.lines, message.unused}) {
        out.put<std::uint8_t>(value);
    }
}

Writer startBlock(std::size_t count, std::uint16_t detail) {
    Writer out;
    out.put<std::uint16_t>(count);
    out.put<std::uint16_t>(detail);
    out.put<std::uint32_t>(0);
    return out;
}

void addBlock(Writer& file, std::string_view tag, Writer body) {
    body.fill(kTextHeader);
    body.align(kFileHeader);
    const std::size_t size = body.size();
    file.putText(tag);
    file.put<std::uint32_t>(size);
    file.putBytes(body.view().first(size - kTextHeader));
}

Writer packFlow(const MessageFile& file) {
    Writer out = startBlock(file.nodes.size(), static_cast<std::uint16_t>(file.branches.size()));
    for (const FlowNode& node : file.nodes) {
        out.put(node.kind);
        out.put<std::uint8_t>(node.detail);
        for (const std::uint16_t value : node.values) {
            out.put<std::uint16_t>(value);
        }
    }
    for (const std::uint16_t target : file.branches) {
        out.put<std::uint16_t>(target);
    }
    for (const std::uint16_t target : file.branches) {
        out.put<std::uint8_t>(target == kFlowEnd ? 0xFF : 0);
    }
    return out;
}

Writer packFlowStarts(const MessageFile& file) {
    Writer out = startBlock(file.flows.size(), kFlowSize << 8U);
    for (const auto& [number, node] : file.flows) {
        out.put<std::uint16_t>(number);
        out.put<std::uint16_t>(0);
        out.put<std::uint16_t>(node);
        out.put<std::uint16_t>(0);
    }
    return out;
}

}  // namespace

MessageFile MessageFile::read(ByteView data) {
    const Reader file(data);
    if (!file.hasMagic(kMagic)) {
        fail("this is not a message file");
    }
    const Blocks blocks = readBlocks(file);
    const Reader& entries = need(blocks, "INF1");
    const Reader& texts = need(blocks, "DAT1");
    const Reader& flow = need(blocks, "FLW1");
    const Reader& starts = need(blocks, "FLI1");
    MessageFile out;
    const std::size_t entrySize = entries.at<std::uint16_t>(10);
    for (std::size_t index = 0; index < entries.at<std::uint16_t>(8); ++index) {
        const Reader entry(entries.slice(kBlockHeader + index * entrySize, kEntrySize));
        out.messages.push_back(readMessage(entry, texts));
    }
    std::size_t at = kBlockHeader;
    for (std::size_t left = flow.at<std::uint16_t>(8); left > 0; --left, at += kNodeSize) {
        out.nodes.push_back({static_cast<FlowKind>(flow.at<std::uint8_t>(at)),
                             flow.at<std::uint8_t>(at + 1),
                             {flow.at<std::uint16_t>(at + 2), flow.at<std::uint16_t>(at + 4),
                              flow.at<std::uint16_t>(at + 6)}});
    }
    for (std::size_t left = flow.at<std::uint16_t>(10); left > 0; --left, at += 2) {
        out.branches.push_back(flow.at<std::uint16_t>(at));
    }
    for (std::size_t index = 0; index < starts.at<std::uint16_t>(8); ++index) {
        const std::size_t start = kBlockHeader + index * kFlowSize;
        out.flows[starts.at<std::uint16_t>(start)] = starts.at<std::uint16_t>(start + 4);
    }
    return out;
}

Bytes MessageFile::write() const {
    Writer entries = startBlock(messages.size(), kEntrySize);
    Writer texts;
    const bool isSorted = std::ranges::is_sorted(messages, {}, &MessageText::id);
    Writer ids = startBlock(messages.size(), isSorted ? kSortedIds : 0);
    texts.put<std::uint8_t>(0);
    for (const MessageText& message : messages) {
        writeMessage(entries, message, texts.size());
        texts.putText(message.text);
        texts.put<std::uint8_t>(0);
        ids.put<std::uint32_t>(message.id);
    }
    Writer body;
    addBlock(body, "INF1", std::move(entries));
    addBlock(body, "DAT1", std::move(texts));
    addBlock(body, "MID1", std::move(ids));
    addBlock(body, "FLW1", packFlow(*this));
    addBlock(body, "FLI1", packFlowStarts(*this));
    Writer out;
    out.putText(kMagic);
    out.put<std::uint32_t>(kFileHeader + body.size());
    out.put<std::uint32_t>(5);
    out.put<std::uint8_t>(kLatin);
    out.align(kFileHeader);
    out.putBytes(body.view());
    return out.take();
}

}  // namespace stagekit
