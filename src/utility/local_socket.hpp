#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace stagekit {

struct Packet {
    std::string text;
    std::uint16_t from = 0;
};

class LocalSocket {
public:
    explicit LocalSocket(std::uint16_t port);
    ~LocalSocket();
    LocalSocket(const LocalSocket&) = delete;
    LocalSocket& operator=(const LocalSocket&) = delete;

    [[nodiscard]] std::uint16_t port() const;
    [[nodiscard]] std::optional<Packet> receive();
    void send(std::string_view text, std::uint16_t to);

private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace stagekit
