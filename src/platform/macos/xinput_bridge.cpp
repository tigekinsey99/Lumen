/**
 * @file src/platform/macos/xinput_bridge.cpp
 * @brief UDP publisher that forwards gamepad state to Wine XInput bridge DLLs.
 */
#include "src/platform/macos/xinput_bridge.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include "src/logging.h"

namespace platf::xinput_bridge {
  using namespace std::literals;
  using steady = std::chrono::steady_clock;

  constexpr auto HEARTBEAT_INTERVAL = 500ms;
  constexpr int POLL_TIMEOUT_MS = 100;  ///< also bounds shutdown latency

  static bool same_addr(const sockaddr_in &a, const sockaddr_in &b) {
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
  }

  sender_t::sender_t(std::uint16_t port) {
    fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
      BOOST_LOG(error) << "XInput bridge: socket() failed: "sv << std::strerror(errno);
      return;
    }
    // Never block the input thread on a full socket buffer
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);

    sockaddr_in addr {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
      BOOST_LOG(error) << "XInput bridge: cannot bind UDP 127.0.0.1:"sv << port << ": "sv << std::strerror(errno)
                       << " (is an old fixed-port xinput bridge DLL still running in Wine?)"sv;
      close(fd);
      fd = -1;
      return;
    }

    worker = std::thread(&sender_t::worker_loop, this);
    BOOST_LOG(info) << "XInput bridge: listening for DLL subscribers on 127.0.0.1:"sv << port;
  }

  sender_t::~sender_t() {
    {
      std::lock_guard lg(mtx);
      for (int i = 0; i < MAX_SLOTS; i++) {
        if (slots[i].connected) {
          slots[i].connected = false;
          slots[i].state = {};
          send_slot_locked(i);
        }
      }
    }
    stopping = true;
    if (worker.joinable()) {
      worker.join();
    }
    if (fd >= 0) {
      close(fd);
    }
  }

  void sender_t::send_slot_to_locked(int slot, const sockaddr_in &addr) {
    auto &s = slots[slot];
    std::uint8_t buf[PACKET_SIZE];
    encode(buf, static_cast<std::uint8_t>(slot), s.connected, s.state, ++s.seq);
    // Errors (e.g. a subscriber that just exited) are expected; ignore.
    sendto(fd, buf, sizeof(buf), 0, reinterpret_cast<const sockaddr *>(&addr), sizeof(addr));
  }

  void sender_t::send_slot_locked(int slot) {
    if (fd < 0) {
      return;
    }
    for (const auto &sub : subscribers) {
      send_slot_to_locked(slot, sub.addr);
    }
  }

  void sender_t::handle_subscribe_locked(const sockaddr_in &from) {
    auto now = steady::now();
    for (auto &sub : subscribers) {
      if (same_addr(sub.addr, from)) {
        sub.last_seen = now;
        return;
      }
    }
    if (subscribers.size() >= MAX_SUBSCRIBERS) {
      BOOST_LOG(warning) << "XInput bridge: subscriber limit ("sv << MAX_SUBSCRIBERS << ") reached, ignoring port "sv << ntohs(from.sin_port);
      return;
    }
    subscribers.push_back({from, now});
    BOOST_LOG(info) << "XInput bridge: new subscriber 127.0.0.1:"sv << ntohs(from.sin_port) << " ("sv << subscribers.size() << " total)"sv;
    // Bring the new subscriber up to date right away
    for (int i = 0; i < MAX_SLOTS; i++) {
      if (slots[i].connected) {
        send_slot_to_locked(i, from);
      }
    }
  }

  void sender_t::expire_subscribers_locked() {
    auto cutoff = steady::now() - std::chrono::milliseconds(SUBSCRIBER_TIMEOUT_MS);
    for (auto it = subscribers.begin(); it != subscribers.end();) {
      if (it->last_seen < cutoff) {
        BOOST_LOG(info) << "XInput bridge: subscriber 127.0.0.1:"sv << ntohs(it->addr.sin_port) << " expired"sv;
        it = subscribers.erase(it);
      } else {
        ++it;
      }
    }
  }

  void sender_t::connect_slot(int slot) {
    if (slot < 0 || slot >= MAX_SLOTS) {
      return;
    }
    std::lock_guard lg(mtx);
    slots[slot].connected = true;
    slots[slot].state = {};
    send_slot_locked(slot);
  }

  void sender_t::disconnect_slot(int slot) {
    if (slot < 0 || slot >= MAX_SLOTS) {
      return;
    }
    std::lock_guard lg(mtx);
    slots[slot].connected = false;
    slots[slot].state = {};
    send_slot_locked(slot);
  }

  void sender_t::update(int slot, const state_t &state) {
    if (slot < 0 || slot >= MAX_SLOTS) {
      return;
    }
    std::lock_guard lg(mtx);
    if (!slots[slot].connected) {
      return;
    }
    slots[slot].state = state;
    send_slot_locked(slot);
  }

  void sender_t::worker_loop() {
    auto next_heartbeat = steady::now() + HEARTBEAT_INTERVAL;
    while (!stopping) {
      pollfd pfd {fd, POLLIN, 0};
      int r = poll(&pfd, 1, POLL_TIMEOUT_MS);

      std::lock_guard lg(mtx);
      if (r > 0 && (pfd.revents & POLLIN)) {
        // Drain all pending datagrams
        for (;;) {
          std::uint8_t buf[64];
          sockaddr_in from {};
          socklen_t fromlen = sizeof(from);
          auto n = recvfrom(fd, buf, sizeof(buf), 0, reinterpret_cast<sockaddr *>(&from), &fromlen);
          if (n < 0) {
            break;  // EAGAIN (drained) or transient error
          }
          if (from.sin_family == AF_INET && from.sin_addr.s_addr == htonl(INADDR_LOOPBACK) &&
              is_subscribe(buf, static_cast<std::size_t>(n))) {
            handle_subscribe_locked(from);
          }
        }
      }

      auto now = steady::now();
      if (now >= next_heartbeat) {
        next_heartbeat = now + HEARTBEAT_INTERVAL;
        expire_subscribers_locked();
        for (int i = 0; i < MAX_SLOTS; i++) {
          if (slots[i].connected) {
            send_slot_locked(i);
          }
        }
      }
    }
  }
}  // namespace platf::xinput_bridge
