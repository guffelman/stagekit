#include "stagekit/formats/archive.hpp"

#include <confluence/rarc.h>

#include <algorithm>
#include <cctype>
#include <memory>

#include "stagekit/formats/yaz0.hpp"
#include "stagekit/utility/text.hpp"
#include "utility/c_memory.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kHeaderSize = 0x20;
constexpr std::size_t kNodeSize = 0x10;
constexpr std::size_t kEntrySize = 0x14;
constexpr std::uint32_t kFileFlags = 0x11;
constexpr std::uint32_t kFolderFlags = 0x02;
constexpr std::uint32_t kNameMask = 0xFFFFFF;
constexpr std::size_t kInfoSize = 0x20;
constexpr std::uint32_t kNoId = 0xFFFF;

class ArchiveWriter {
public:
    ArchiveWriter() {
        addName(".");
        addName("..");
    }

    std::size_t addName(const std::string& name) {
        const auto [found, added] = offsets_.try_emplace(name, names_.size());
        if (added) {
            names_.putText(name);
            names_.fill(1);
        }
        return found->second;
    }

    void addFolder(const std::string& name, std::uint32_t node) {
        addEntry(kNoId, kFolderFlags, name, node, kNodeSize);
    }

    void addFiles(const Archive::Folder& files) {
        for (const auto& [name, data] : files) {
            addEntry(count_, kFileFlags, name, files_.size(), data.size());
            files_.putBytes(data);
            files_.align(kHeaderSize);
        }
    }

    void addNode(std::string tag, const std::string& name, std::uint32_t first) {
        std::ranges::transform(tag, tag.begin(),
                               [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        nodes_.putFixedText(tag.substr(0, 4), 4, ' ');
        nodes_.put<std::uint32_t>(addName(name));
        nodes_.put<std::uint16_t>(nameHash(name));
        nodes_.put<std::uint16_t>(count_ - first);
        nodes_.put<std::uint32_t>(first);
    }

    [[nodiscard]] std::uint32_t count() const { return count_; }

    Bytes finish() {
        const std::size_t nodeCount = nodes_.size() / kNodeSize;
        for (Writer* part : {&nodes_, &entries_, &names_}) {
            part->align(kHeaderSize);
        }
        const std::size_t entryOffset = kHeaderSize + nodes_.size();
        const std::size_t nameOffset = entryOffset + entries_.size();
        const std::size_t dataOffset = nameOffset + names_.size();
        Writer out;
        out.putText("RARC");
        for (const std::size_t value :
             {kHeaderSize + dataOffset + files_.size(), kHeaderSize, dataOffset, files_.size(),
              files_.size(), std::size_t{0}, std::size_t{0}, nodeCount, kHeaderSize,
              std::size_t{count_}, entryOffset, names_.size(), nameOffset}) {
            out.put<std::uint32_t>(value);
        }
        out.put<std::uint16_t>(count_);
        out.put<std::uint8_t>(1);
        out.fill(5);
        for (const Writer* part : {&nodes_, &entries_, &names_, &files_}) {
            out.putBytes(part->view());
        }
        return out.take();
    }

private:
    void addEntry(std::uint32_t id, std::uint32_t flags, const std::string& name,
                  std::size_t offset, std::size_t size) {
        entries_.put<std::uint16_t>(id);
        entries_.put<std::uint16_t>(nameHash(name));
        entries_.put<std::uint32_t>(flags << 24U | addName(name));
        entries_.put<std::uint32_t>(offset);
        entries_.put<std::uint32_t>(size);
        entries_.put<std::uint32_t>(0);
        ++count_;
    }

    std::map<std::string, std::size_t> offsets_;
    std::uint32_t count_ = 0;
    Writer nodes_, entries_, names_, files_;
};

struct CloseArchive {
    void operator()(GCArc* archive) const { gc_arc_close(archive); }
};
using OpenArchive = std::unique_ptr<GCArc, CloseArchive>;

struct Names {
    std::string root;
    std::vector<std::string> entries;
};

Names readNames(const Reader& in) {
    const std::size_t start = in.at<std::uint32_t>(8);
    const Reader info(in.slice(start, kInfoSize));
    if (start + in.at<std::uint32_t>(12) > in.size()) {
        fail("a damaged RARC archive");
    }
    const std::size_t nodeCount = info.at<std::uint32_t>(0);
    const std::size_t entryCount = info.at<std::uint32_t>(8);
    const std::size_t names = start + info.at<std::uint32_t>(20);
    const Reader nodes(in.slice(start + info.at<std::uint32_t>(4), nodeCount * kNodeSize));
    const Reader entries(in.slice(start + info.at<std::uint32_t>(12), entryCount * kEntrySize));
    Names out{in.text(names + nodes.at<std::uint32_t>(4)), {}};
    for (std::size_t index = 0; index < entryCount; ++index) {
        out.entries.push_back(
            in.text(names + (entries.at<std::uint32_t>(index * kEntrySize + 4) & kNameMask)));
    }
    return out;
}

std::string parentFolder(std::string_view path, const std::string& root) {
    const std::size_t end = path.rfind('/');
    if (end == std::string_view::npos) {
        return root;
    }
    const std::string_view parent = path.substr(0, end);
    return std::string(parent.substr(parent.rfind('/') + 1));
}

}  // namespace

Archive Archive::read(ByteView source) {
    const Bytes data = yaz0::decompressIfNeeded(source);
    const Reader in(data);
    if (!in.hasMagic("RARC")) {
        fail("not a RARC archive");
    }
    Names names = readNames(in);
    Archive out(std::move(names.root));
    out.entries_ = std::move(names.entries);
    const OpenArchive archive(gc_arc_open_mem(data.data(), data.size()));
    if (!archive) {
        fail("a damaged RARC archive");
    }
    for (int index = 0; index < gc_arc_entry_count(archive.get()); ++index) {
        const GCEntry* entry = gc_arc_entry(archive.get(), index);
        if (entry->type != GC_ENTRY_FILE || entry->name == nullptr) {
            continue;
        }
        void* content = nullptr;
        std::size_t size = 0;
        if (gc_arc_read_file(archive.get(), index, &content, &size) != 0) {
            fail("{} is damaged in archive {}", entry->name, out.root_);
        }
        const std::string_view path = entry->name;
        const std::string name(path.substr(path.rfind('/') + 1));
        out.folders_[parentFolder(path, out.root_)][name] =
            yaz0::decompressIfNeeded(takeBytes(content, size));
    }
    return out;
}

const std::string& Archive::entryName(std::size_t index) const {
    if (index >= entries_.size()) {
        fail("archive {} has no entry {}", root_, index);
    }
    return entries_[index];
}

std::size_t Archive::entryOf(std::string_view name) const {
    const auto found = std::ranges::find(entries_, name);
    if (found == entries_.end()) {
        fail("{} is not in archive {}", name, root_);
    }
    return static_cast<std::size_t>(found - entries_.begin());
}

Bytes Archive::write() const {
    ArchiveWriter builder;
    builder.addName(root_);
    std::vector<const Folders::value_type*> below;
    for (const auto& folder : folders_) {
        if (folder.first == root_) {
            builder.addFiles(folder.second);
        } else {
            below.push_back(&folder);
            builder.addFolder(folder.first, static_cast<std::uint32_t>(below.size()));
        }
    }
    builder.addFolder(".", 0);
    builder.addFolder("..", 0xFFFFFFFF);
    builder.addNode("ROOT", root_, 0);
    for (std::uint32_t index = 0; const auto* folder : below) {
        const std::uint32_t first = builder.count();
        builder.addFiles(folder->second);
        builder.addFolder(".", ++index);
        builder.addFolder("..", 0);
        builder.addNode(folder->first, folder->first, first);
    }
    return builder.finish();
}

void Archive::add(const std::string& folder, const std::string& name, Bytes data) {
    if (find(name) != nullptr) {
        fail("{} is already in the archive", name);
    }
    folders_[folder].emplace(name, std::move(data));
}

void Archive::replace(std::string_view name, Bytes data) {
    for (auto& [folder, files] : folders_) {
        if (const auto found = files.find(name); found != files.end()) {
            found->second = std::move(data);
            return;
        }
    }
    fail("{} is not in archive {}", name, root_);
}

const Bytes* Archive::find(std::string_view name) const {
    for (const auto& [folder, files] : folders_) {
        if (const auto found = files.find(name); found != files.end()) {
            return &found->second;
        }
    }
    return nullptr;
}

const Bytes& Archive::get(std::string_view name) const {
    if (const Bytes* data = find(name)) {
        return *data;
    }
    fail("{} is not in archive {}", name, root_);
}

}  // namespace stagekit
