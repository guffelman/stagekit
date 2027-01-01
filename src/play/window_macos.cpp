#include <ApplicationServices/ApplicationServices.h>

#include <memory>

#include "stagekit/play/window.hpp"
#include "stagekit/utility/error.hpp"
#include "stagekit/utility/process.hpp"

namespace stagekit::play {
namespace {

constexpr double kMinHeight = 200;

double numberIn(CFDictionaryRef window, CFStringRef key) {
    double value = 0;
    const auto* number = static_cast<CFNumberRef>(CFDictionaryGetValue(window, key));
    if (number != nullptr) {
        CFNumberGetValue(number, kCFNumberDoubleType, &value);
    }
    return value;
}

long windowOf(long process) {
    const std::unique_ptr<const __CFArray, decltype(&CFRelease)> windows(
        CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID), &CFRelease);
    const CFIndex count = windows ? CFArrayGetCount(windows.get()) : 0;
    for (CFIndex index = 0; index < count; ++index) {
        const auto* window =
            static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(windows.get(), index));
        const auto* bounds =
            static_cast<CFDictionaryRef>(CFDictionaryGetValue(window, kCGWindowBounds));
        CGRect area{};
        if (bounds != nullptr && CGRectMakeWithDictionaryRepresentation(bounds, &area) &&
            static_cast<long>(numberIn(window, kCGWindowOwnerPID)) == process &&
            area.size.height > kMinHeight) {
            return static_cast<long>(numberIn(window, kCGWindowNumber));
        }
    }
    fail("the game has no window to capture");
}

}  // namespace

void captureWindow(long process, const std::filesystem::path& target) {
    std::filesystem::create_directories(std::filesystem::absolute(target).parent_path());
    Command command;
    command.program = "/usr/sbin/screencapture";
    command.arguments = {"-x", "-o", std::format("-l{}", windowOf(process)), target.string()};
    if (run(command) != 0 || !std::filesystem::is_regular_file(target)) {
        fail("could not capture the game, allow screen recording for the app that started it");
    }
}

}  // namespace stagekit::play
