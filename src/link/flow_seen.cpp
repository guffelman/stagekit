#include "stagekit/link/flow_seen.hpp"

#include "stagekit/utility/files.hpp"
#include "stagekit/utility/text.hpp"
#include "utility/embedded.hpp"

namespace stagekit {

std::string flowRecorder(std::string_view script, unsigned version) {
    std::string code(embedded::kFlowSeen);
    replaceAll(code, "@name@", jsonText(script));
    replaceAll(code, "@version@", std::to_string(version));
    replaceAll(code, "\n", " ");
    replaceAll(code, "\t", "");
    return code;
}

}  // namespace stagekit
