#include "stagekit/utility/demangle.hpp"

#if __has_include(<cxxabi.h>)
#include <cxxabi.h>

#include <cstdlib>
#include <memory>
#endif

namespace stagekit {

std::string demangle(const std::string& symbol) {
#if __has_include(<cxxabi.h>)
    const std::unique_ptr<char, decltype(&std::free)> name(
        abi::__cxa_demangle(symbol.c_str(), nullptr, nullptr, nullptr), &std::free);
    return name ? name.get() : symbol;
#else
    return symbol;
#endif
}

}  // namespace stagekit
