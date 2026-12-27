#pragma once

#include <memory>

#include "stagekit/plugin/format.hpp"

namespace stagekit {

struct KnownFormat {
    FormatInfo info;
    std::shared_ptr<const IFormat> format;
};

class Formats {
public:
    void add(const std::vector<std::shared_ptr<const IFormat>>& formats);

    [[nodiscard]] const std::vector<KnownFormat>& all() const { return formats_; }
    [[nodiscard]] const KnownFormat& reader(const std::filesystem::path& file) const;
    [[nodiscard]] const KnownFormat& writer(const std::filesystem::path& file) const;
    [[nodiscard]] std::vector<std::string> convert(const std::filesystem::path& from,
                                                   const std::filesystem::path& to,
                                                   const OptionValues& options) const;

private:
    std::vector<KnownFormat> formats_;
};

}  // namespace stagekit
