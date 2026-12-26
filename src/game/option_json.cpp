#include "game/option_json.hpp"

namespace stagekit {

using nlohmann::json;

json optionToJson(const OptionValue& value) {
    return std::visit([](const auto& held) { return json(held); }, value);
}

OptionValue readOptionValue(const json& in) {
    if (in.is_boolean()) {
        return in.get<bool>();
    }
    if (in.is_number()) {
        return in.get<double>();
    }
    return in.get<std::string>();
}

}  // namespace stagekit
