#include "stagekit/import/blender.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

#include "stagekit/utility/files.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit {
namespace {

constexpr std::array<const char*, 2> kBlenderPaths{
    "/Applications/Blender.app/Contents/MacOS/Blender",
    "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe"};

constexpr std::size_t kMaxLogSize = 1500;

constexpr const char* kExportScript =
    "import bpy, sys; bpy.ops.export_scene.gltf(filepath=sys.argv[-1], export_format='GLB', "
    "export_extras=True, export_apply=True, export_animations=False, export_yup=True)";

constexpr const char* kMotionScript = R"py(
import bpy, sys
scene = bpy.context.scene
for thing in scene.objects:
    if thing.type == 'ARMATURE':
        thing.data.pose_position = 'POSE'
bpy.ops.export_scene.gltf(
    filepath=sys.argv[-1], export_format='GLB', export_yup=True, export_animations=True,
    export_animation_mode='SCENE', export_anim_scene_split_object=False, export_frame_range=True,
    export_force_sampling=True, export_frame_step=1, export_optimize_animation_size=False,
    export_anim_slide_to_zero=True, export_materials='NONE', export_skins=True)
)py";

constexpr const char* kCharacterScript = R"py(
import bpy, sys
source, target = sys.argv[-2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.fps, scene.render.fps_base = 30, 1.0
bpy.ops.import_scene.gltf(filepath=source, bone_heuristic='BLENDER')
ends = [action.frame_range[1] for action in bpy.data.actions]
scene.frame_start, scene.frame_end = 0, max(1, round(max(ends, default=1)))
scene.frame_set(0)
for thing in scene.objects:
    thing.select_set(False)
    if thing.type == 'ARMATURE':
        thing.show_in_front = True
        thing.data.display_type = 'STICK'
        bpy.context.view_layer.objects.active = thing
for image in bpy.data.images:
    if not image.packed_file and image.has_data:
        image.pack()
bpy.ops.wm.save_as_mainfile(filepath=target, check_existing=False)
)py";

constexpr const char* kImportScript = R"py(
import bpy, os, sys
source, target = sys.argv[-2:]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
if os.path.splitext(source)[1].lower() == '.bvh':
    bpy.ops.import_anim.bvh(filepath=source, update_scene_fps=True, update_scene_duration=True)
else:
    bpy.ops.wm.fbx_import(filepath=source)
bpy.ops.export_scene.gltf(
    filepath=target, export_format='GLB', export_yup=True, export_animations=True,
    export_animation_mode='ACTIONS', export_force_sampling=True, export_frame_step=1,
    export_optimize_animation_size=False, export_anim_slide_to_zero=True,
    export_materials='NONE', export_skins=True)
)py";

void runScript(const char* script, const std::filesystem::path& source,
               const std::filesystem::path& target) {
    const std::string from = std::filesystem::absolute(source).string();
    const std::string to = std::filesystem::absolute(target).string();
    Command command;
    command.program = blenderProgram();
    command.arguments = {"--background", "--factory-startup", "--disable-autoexec"};
    if (source.extension() == ".blend") {
        command.arguments.push_back(from);
    }
    command.arguments.insert(command.arguments.end(),
                             {"--python-exit-code", "1", "--python-expr", script, "--", from, to});
    command.output = target.string() + ".log";
    const int code = run(command);
    if (code != 0 || !std::filesystem::is_regular_file(target)) {
        const std::string log = readText(command.output);
        fail("Blender could not turn {} into {} (exit code {})\n{}", source.string(),
             target.filename().string(), code,
             log.substr(log.size() - std::min(log.size(), kMaxLogSize)));
    }
    std::filesystem::remove(command.output);
}

}  // namespace

std::string blenderProgram() {
    if (const char* chosen = std::getenv("STAGEKIT_BLENDER"); chosen != nullptr) {
        return chosen;
    }
    for (const char* path : kBlenderPaths) {
        if (std::filesystem::is_regular_file(path)) {
            return path;
        }
    }
    return "blender";
}

void exportBlend(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(kExportScript, blend, target);
}

void exportMotion(const std::filesystem::path& blend, const std::filesystem::path& target) {
    runScript(kMotionScript, blend, target);
}

void importMotion(const std::filesystem::path& source, const std::filesystem::path& target) {
    runScript(kImportScript, source, target);
}

void makeBlend(const std::filesystem::path& character, const std::filesystem::path& target) {
    runScript(kCharacterScript, character, target);
}

}  // namespace stagekit
