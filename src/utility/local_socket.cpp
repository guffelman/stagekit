#include <utility>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include "stagekit/utility/error.hpp"
#include "utility/local_socket.hpp"

namespace stagekit {
namespace {

constexpr std::size_t kLargestMessage = 65536;

sockaddr_in localAddress(std::uint16_t port) {
    sockaddr_in out{};
    out.sin_family = AF_INET;
    out.sin_port = htons(port);
    out.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return out;
}

#ifdef _WIN32
using Handle = SOCKET;
using Size = int;

constexpr Handle kClosed = INVALID_SOCKET;

bool neverWait(Handle handle) {
    u_long on = 1;
    return ::ioctlsocket(handle, FIONBIO, &on) == 0;
}

void close(Handle handle) { ::closesocket(handle); }

struct Network {
    Network() {
        WSADATA data{};
        if (::WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            fail("Windows networking is not available");
        }
    }
    Network(const Network&) = delete;
    Network& operator=(const Network&) = delete;
    ~Network() { ::WSACleanup(); }
};
#else
using Handle = int;
using Size = socklen_t;

constexpr Handle kClosed = -1;

bool neverWait(Handle handle) { return ::fcntl(handle, F_SETFL, O_NONBLOCK) == 0; }

void close(Handle handle) { ::close(handle); }

struct Network {};
#endif

}  // namespace

struct LocalSocket::State {
    Network network;
    Handle handle = ::socket(AF_INET, SOCK_DGRAM, 0);
    std::uint16_t port = 0;

    State() = default;
    State(const State&) = delete;
    State& operator=(const State&) = delete;
    ~State() {
        if (handle != kClosed) {
            close(handle);
        }
    }
};

LocalSocket::LocalSocket(std::uint16_t port) : state_(std::make_unique<State>()) {
    sockaddr_in address = localAddress(port);
    auto* const plain = reinterpret_cast<sockaddr*>(&address);
    Size size = sizeof(address);
    if (state_->handle == kClosed || ::bind(state_->handle, plain, size) != 0 ||
        ::getsockname(state_->handle, plain, &size) != 0 || !neverWait(state_->handle)) {
        fail("cannot open a local connection for the game");
    }
    state_->port = ntohs(address.sin_port);
}

LocalSocket::~LocalSocket() = default;

std::uint16_t LocalSocket::port() const { return state_->port; }

std::optional<Packet> LocalSocket::receive() {
    std::string text(kLargestMessage, '\0');
    sockaddr_in address{};
    Size size = sizeof(address);
    const auto count = ::recvfrom(state_->handle, text.data(), static_cast<int>(text.size()), 0,
                                  reinterpret_cast<sockaddr*>(&address), &size);
    if (count < 0) {
        return std::nullopt;
    }
    text.resize(static_cast<std::size_t>(count));
    return Packet{std::move(text), ntohs(address.sin_port)};
}

void LocalSocket::send(std::string_view text, std::uint16_t to) {
    const sockaddr_in address = localAddress(to);
    ::sendto(state_->handle, text.data(), static_cast<int>(text.size()), 0,
             reinterpret_cast<const sockaddr*>(&address), sizeof(address));
}

}  // namespace stagekit
