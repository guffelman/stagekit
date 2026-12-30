#include "stagekit/plugin/formats.hpp"

#include <algorithm>
#include <fstream>
#include <set>
#include <utility>

#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "stagekit/utility/project_paths.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

using Endings = std::vector<std::string> FormatInfo::*;

constexpr std::size_t kStartSize = 256;

Bytes startOf(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) {
        fail("cannot open {}", file.string());
    }
    Bytes out(kStartSize);
    in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(out.size()));
    out.resize(static_cast<std::size_t>(in.gcount()));
    return out;
}

std::string joined(const std::set<std::string>& words) {
    std::string out;
    for (const std::string& word : words) {
        out += (out.empty() ? "" : ", ") + word;
    }
    return out;
}

std::vector<const KnownFormat*> formatsFor(const std::vector<KnownFormat>& formats,
                                           const fs::path& file, Endings endings) {
    const std::string ending = lowerExtension(file);
    std::vector<const KnownFormat*> out;
    std::set<std::string> known;
    for (const KnownFormat& format : formats) {
        const std::vector<std::string>& all = format.info.*endings;
        known.insert(all.begin(), all.end());
        if (std::ranges::find(all, ending) != all.end()) {
            out.push_back(&format);
        }
    }
    if (out.empty()) {
        fail("stagekit cannot {} {}, only {}", endings == &FormatInfo::reads ? "read" : "write",
             file.filename().string(), joined(known));
    }
    return out;
}

fs::path placeFor(const fs::path& target) {
    const fs::path place = fs::weakly_canonical(fs::absolute(target));
    if (fs::is_directory(place)) {
        fail("{} is a folder, name a file", target.string());
    }
    return place;
}

}  // namespace

void Formats::add(const std::vector<std::shared_ptr<const IFormat>>& formats) {
    std::vector<KnownFormat> added;
    for (const auto& format : formats) {
        if (format == nullptr) {
            fail("it gave a format that is not there");
        }
        added.push_back({format->info(), format});
    }
    formats_.insert(formats_.end(), added.begin(), added.end());
}

const KnownFormat& Formats::reader(const fs::path& file) const {
    std::vector<const KnownFormat*> found = formatsFor(formats_, file, &FormatInfo::reads);
    if (found.size() == 1) {
        return *found.front();
    }
    const Bytes start = startOf(file);
    std::erase_if(found,
                  [&](const KnownFormat* known) { return !known->format->recognises(start); });
    if (found.empty()) {
        fail("no format knows what is inside {}", file.filename().string());
    }
    if (found.size() > 1) {
        std::set<std::string> titles;
        for (const KnownFormat* known : found) {
            titles.insert(known->info.title);
        }
        fail("more than one format fits {}: {}", file.filename().string(), joined(titles));
    }
    return *found.front();
}

const KnownFormat& Formats::writer(const fs::path& file) const {
    return *formatsFor(formats_, file, &FormatInfo::writes).front();
}

std::vector<std::string> Formats::convert(const fs::path& from, const fs::path& to,
                                          const OptionValues& options) const {
    if (!fs::is_regular_file(from)) {
        fail("there is no file {}", from.string());
    }
    const IFormat& source = *reader(from).format;
    const IFormat& target = *writer(to).format;
    const fs::path place = placeFor(to);
    const Asset asset = source.read(from, options);

    fs::create_directories(place.parent_path());
    const TemporaryFolder draft(place.parent_path());
    const fs::path made = draft.path() / place.filename();
    std::vector<std::string> lost = target.write(asset, made, options);
    fs::rename(made, place);
    return lost;
}

}  // namespace stagekit
