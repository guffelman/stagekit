#include "courage/import/texture_list.hpp"

#include <algorithm>
#include <format>
#include <set>
#include <vector>

#include "stagekit/utility/files.hpp"
#include "stagekit/utility/json_text.hpp"
#include "stagekit/utility/xxhash64.hpp"

namespace stagekit {

using importer::Json;

namespace {

constexpr std::size_t kUnreadHeader = 0x14;

bool isDonor(const Json& donor) {
    constexpr std::size_t kNames = 3;
    if (!donor.is_array() || donor.size() < kNames || donor.size() > kNames + 1 ||
        !std::all_of(donor.begin(), donor.begin() + kNames,
                     [](const Json& name) { return name.is_string(); })) {
        return false;
    }
    return donor.size() == kNames || donor[kNames].is_number_unsigned();
}

}  // namespace

importer::TextureList readTextureList(const std::filesystem::path& list,
                                      const importer::GltfFile& model) {
    if (!std::filesystem::exists(list)) {
        return {};
    }
    importer::TextureList out{.file = list.filename().string()};
    std::vector<std::string> names;
    for (const Json& image : importer::list(model.root(), "images")) {
        names.push_back(image.value("name", std::format("image{}", names.size())));
    }
    std::set<std::string> listed;
    try {
        const Json given = parseJson(readText(list));
        const Json& entries = given.at("textures");
        if (!entries.is_array()) {
            fail("{} is not a usable texture list: textures must be a list", out.file);
        }
        for (const Json& entry : entries) {
            const auto name = entry.at("name").get<std::string>();
            if (const auto count = std::ranges::count(names, name); count != 1) {
                fail("{} lists {}, but the model has {} pictures with that name", out.file, name,
                     count);
            }
            if (!listed.insert(name).second) {
                fail("{} lists {} twice", out.file, name);
            }
            if (const Json donor = entry.value("donor", Json()); !donor.is_null()) {
                if (!isDonor(donor)) {
                    fail(
                        "{} gives {} the donor {}. A donor is a list of an archive, a model and a "
                        "texture, and a whole number from 0 when the model has several with that "
                        "name",
                        out.file, name, donor.dump());
                }
                out.donors[name] = donor.dump();
            }
        }
    } catch (const Json::exception& error) {
        fail("{} is not a usable texture list: {}", out.file, error.what());
    }
    return out;
}

void addTextureList(Archive& archive, const std::string& file, const Model& model,
                    std::string_view place) {
    Json entries = Json::array();
    for (std::size_t index = 0; index < model.textures.size(); ++index) {
        const Texture& texture = model.textures[index];
        if (!texture.donor.empty()) {
            entries.push_back(
                {{"index", index}, {"name", texture.name}, {"donor", Json::parse(texture.donor)}});
        }
    }
    if (!entries.empty()) {
        const std::string text = Json{{"textures", std::move(entries)}}.dump(2);
        archive.add("bmdr/json", importer::textureListFile(file).string(),
                    Bytes(text.begin(), text.end()));
        const std::string owner = std::format("{}/{}{}", place, file, text);
        Writer mark;
        mark.put<std::uint64_t>(xxHash64(Bytes(owner.begin(), owner.end())));
        Bytes marked = archive.get(file);
        std::ranges::copy(mark.view(), marked.begin() + kUnreadHeader);
        archive.replace(file, std::move(marked));
    }
}

}  // namespace stagekit
