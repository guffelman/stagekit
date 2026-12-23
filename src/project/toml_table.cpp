#include "project/toml_table.hpp"

#include <algorithm>
#include <limits>

namespace stagekit::project {

Table Table::from(const toml::node& node, const std::string& where) {
    if (!node.is_table()) {
        fail("{}: must be a table", where);
    }
    return {*node.as_table(), where};
}

void Table::allowOnly(std::initializer_list<std::string_view> keys) const {
    for (const auto& [key, value] : data_) {
        if (std::ranges::find(keys, key.str()) == keys.end()) {
            std::string known;
            for (const std::string_view name : keys) {
                known += (known.empty() ? "" : ", ") + std::string(name);
            }
            fail("{}: unknown setting '{}', expected one of: {}", where_, key.str(), known);
        }
    }
}

std::string Table::text(std::string_view key) const {
    const auto value = data_[key].value_exact<std::string>();
    if (!value) {
        fail("{}: {} must be text", where_, key);
    }
    return *value;
}

std::string Table::text(std::string_view key, std::string_view fallback) const {
    return has(key) ? text(key) : std::string(fallback);
}

unsigned Table::number(std::string_view key, unsigned fallback) const {
    if (!has(key)) {
        return fallback;
    }
    const auto value = data_[key].value_exact<std::int64_t>();
    if (!value || *value < 0 || *value > std::numeric_limits<int>::max()) {
        fail("{}: {} must be a whole number, 0 or more", where_, key);
    }
    return static_cast<unsigned>(*value);
}

float Table::real(std::string_view key, float fallback) const {
    if (!has(key)) {
        return fallback;
    }
    const auto value = data_[key].value<double>();
    if (!value) {
        fail("{}: {} must be a number", where_, key);
    }
    return static_cast<float>(*value);
}

bool Table::flag(std::string_view key) const {
    if (!has(key)) {
        return false;
    }
    const auto value = data_[key].value_exact<bool>();
    if (!value) {
        fail("{}: {} must be true or false", where_, key);
    }
    return *value;
}

const toml::array* Table::list(std::string_view key) const {
    if (has(key) && !data_[key].is_array()) {
        fail("{}: {} must be a list", where_, key);
    }
    return data_[key].as_array();
}

Table Table::child(std::string_view key) const {
    static const toml::table kEmpty;
    const toml::node* const node = data_.get(key);
    return Table::from(node != nullptr ? *node : kEmpty, std::format("[{}]", key));
}

}  // namespace stagekit::project
