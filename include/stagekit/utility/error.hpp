#pragma once

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

namespace stagekit {

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

template <typename... Args>
[[noreturn]] void fail(std::format_string<Args...> text, Args&&... args) {
    throw Error(std::format(text, std::forward<Args>(args)...));
}

}  // namespace stagekit
