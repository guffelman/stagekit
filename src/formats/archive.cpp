#include "stagekit/formats/archive.hpp"

#include <confluence/rarc.h>

#include <algorithm>
#include <cctype>
#include <memory>
#include <set>
#include <utility>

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

std::string_view leafOf(std::string_view path) { return path.substr(path.rfind('/') + 1); }

std::string parentOf(std::string_view path) {
    const std::size_t end = path.rfind('/');
    return std::string(end == std::string_view::npos ? std::string_view{} : path.substr(0, end));
}

using Children = std::map<std::string, std::set<std::string>>;

Children childrenOf(const Archive::Folders& folders, const std::string& root) {
    Children out;
    for (const std::string& folder : folders | std::views::keys) {
        for (std::string path = folder == root ? "" : folder; !path.empty();) {
            std::string parent = parentOf(path);
            out[parent].insert(path);
            path = std::move(parent);
        }
    }
    return out;
}

template <typename Folders>
auto* locate(Folders& folders, std::string_view path) {
    const std::string_view name = leafOf(path);
    const std::string parent = parentOf(path);
    decltype(&folders.begin()->second.begin()->second) out = nullptr;
    for (auto& [folder, files] : folders) {
        const auto found = files.find(name);
        if (found != files.end() && (parent.empty() || parent == folder)) {
            return out = &found->second;
        }
    }
    return out;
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
    const int count = gc_arc_entry_count(archive.get());
    for (int index = 0; index < count; ++index) {
        const GCEntry* entry = gc_arc_entry(archive.get(), index);
        if (entry->type == GC_ENTRY_FILE && entry->name != nullptr &&
            std::string_view(entry->name).starts_with(out.root_ + "/")) {
            out.folders_.try_emplace("");
        }
    }
    const std::string top = out.topFolder();
    for (int index = 0; index < count; ++index) {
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
        const std::string folder = parentOf(path);
        out.folders_[folder.empty() ? top : folder][std::string(leafOf(path))] =
            yaz0::decompressIfNeeded(takeBytes(content, size));
    }
    return out;
}

std::string Archive::topFolder() const { return folders_.contains("") ? "" : root_; }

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
    struct Listed {
        std::string path;
        std::uint32_t parent;
    };
    const std::string topFiles = topFolder();
    const Children children = childrenOf(folders_, topFiles);
    ArchiveWriter builder;
    builder.addName(root_);
    std::vector<Listed> below;
    const auto addFolder = [&](const std::string& path, std::uint32_t parent) {
        below.push_back({path, parent});
        builder.addFolder(std::string(leafOf(path)), static_cast<std::uint32_t>(below.size()));
    };
    const auto addFiles = [&](const std::string& path) {
        if (const auto found = folders_.find(path); found != folders_.end()) {
            builder.addFiles(found->second);
        }
    };
    const auto foldersIn = [&](const std::string& path) {
        const auto found = children.find(path);
        return found == children.end() ? std::set<std::string>{} : found->second;
    };
    const std::set<std::string> top = foldersIn("");
    const auto afterFiles = top.lower_bound(root_);
    for (const std::string& path : std::ranges::subrange(top.begin(), afterFiles)) {
        addFolder(path, 0);
    }
    addFiles(topFiles);
    for (const std::string& path : std::ranges::subrange(afterFiles, top.end())) {
        addFolder(path, 0);
    }
    builder.addFolder(".", 0);
    builder.addFolder("..", 0xFFFFFFFF);
    builder.addNode("ROOT", root_, 0);
    for (std::uint32_t index = 0; index < below.size();) {
        const auto [path, parent] = below[index++];
        const std::string name(leafOf(path));
        const std::uint32_t first = builder.count();
        if (path != topFiles) {
            addFiles(path);
        }
        for (const std::string& inside : foldersIn(path)) {
            addFolder(inside, index);
        }
        builder.addFolder(".", index);
        builder.addFolder("..", parent);
        builder.addNode(name, name, first);
    }
    return builder.finish();
}

void Archive::add(const std::string& folder, const std::string& name, Bytes data) {
    if (std::ranges::any_of(folders_ | std::views::values,
                            [&](const Folder& files) { return files.contains(name); })) {
        fail("{} is already in the archive", name);
    }
    folders_[folder.empty() ? topFolder() : folder].emplace(name, std::move(data));
}

void Archive::replace(std::string_view name, Bytes data) {
    Bytes* const found = locate(folders_, name);
    if (found == nullptr) {
        fail("{} is not in archive {}", name, root_);
    }
    *found = std::move(data);
}

const Bytes* Archive::find(std::string_view name) const { return locate(folders_, name); }

const Bytes& Archive::get(std::string_view name) const {
    if (const Bytes* data = find(name)) {
        return *data;
    }
    fail("{} is not in archive {}", name, root_);
}

}  // namespace stagekit
