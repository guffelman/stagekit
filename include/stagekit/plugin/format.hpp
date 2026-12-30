#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "stagekit/plugin/asset.hpp"
#include "stagekit/utility/bytes.hpp"

namespace stagekit {

struct FormatOption {
    std::string name;
    std::string help;
};

struct FormatInfo {
    std::string id;
    std::string title;
    std::vector<std::string> reads;
    std::vector<std::string> writes;
    std::vector<FormatOption> options;
};

using OptionValues = std::map<std::string, std::string>;

[[nodiscard]] int numberIn(const OptionValues& options, const std::string& name, int fallback);

class IFormat {
public:
    virtual ~IFormat() = default;

    [[nodiscard]] virtual FormatInfo info() const = 0;
    [[nodiscard]] virtual bool recognises(ByteView start) const = 0;
    [[nodiscard]] virtual Asset read(const std::filesystem::path& file,
                                     const OptionValues& options) const = 0;
    [[nodiscard]] virtual std::vector<std::string> write(const Asset& asset,
                                                         const std::filesystem::path& file,
                                                         const OptionValues& options) const = 0;
};

}  // namespace stagekit
