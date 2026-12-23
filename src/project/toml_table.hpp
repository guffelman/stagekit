#pragma once

#include <initializer_list>
#include <string>

#include <toml++/toml.hpp>

#include "stagekit/utility/error.hpp"

namespace stagekit::project {

class Table {
public:
    Table(const toml::table& data, std::string where) : data_(data), where_(std::move(where)) {}
    [[nodiscard]] static Table from(const toml::node& node, const std::string& where);

    [[nodiscard]] const std::string& where() const { return where_; }
    [[nodiscard]] const toml::table& data() const { return data_; }
    [[nodiscard]] bool has(std::string_view key) const { return data_.contains(key); }
    void allowOnly(std::initializer_list<std::string_view> keys) const;
    [[nodiscard]] std::string text(std::string_view key) const;
    [[nodiscard]] std::string text(std::string_view key, std::string_view fallback) const;
    [[nodiscard]] unsigned number(std::string_view key, unsigned fallback) const;
    [[nodiscard]] float real(std::string_view key, float fallback) const;
    [[nodiscard]] bool flag(std::string_view key) const;
    [[nodiscard]] const toml::array* list(std::string_view key) const;
    [[nodiscard]] Table child(std::string_view key) const;

private:
    const toml::table& data_;
    std::string where_;
};

}  // namespace stagekit::project
