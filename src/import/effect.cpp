#include "stagekit/import/effect.hpp"

#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "import/blender_worker.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/files.hpp"
#include "utility/embedded.hpp"

namespace stagekit {
namespace {

namespace fs = std::filesystem;

void writeKit(const fs::path& folder) {
    const std::array<std::pair<const char*, std::string_view>, 3> modules{
        {{"cards.py", embedded::kEffectCards},
         {"paint.py", embedded::kEffectPaint},
         {"solids.py", embedded::kEffectSolids}}};
    for (const auto& [name, text] : modules) {
        writeText(folder / "stagekit_effects" / name, text);
    }
}

}  // namespace

void buildEffect(const fs::path& script, const fs::path& folder) {
    if (!fs::is_regular_file(script)) {
        fail("there is no script {}", script.string());
    }
    const TemporaryFolder kit;
    writeKit(kit.path());
    std::string runner(embedded::kRunEffect);
    replaceAll(runner, "@kit@", kit.path().generic_string());
    fs::create_directories(folder);
    BlenderWorker().run(runner, script, folder / script.stem().concat(".blend"));
}

}  // namespace stagekit
