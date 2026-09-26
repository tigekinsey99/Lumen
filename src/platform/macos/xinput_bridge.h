/**
 * @file src/platform/macos/xinput_bridge.h
 * @brief UDP publisher that forwards gamepad state to Wine XInput bridge DLLs.
 */
#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <netinet/in.h>
#include <thread>
#include <vector>

#include "src/platform/macos/xinput_bridge_proto.h"

namespace platf::xinput_bridge {
  /**
   * @brief Publishes controller state for up to 4 slots to subscribed DLLs.
   *
   * Binds UDP 127.0.0.1:<port>. Every process that loads the bridge DLL
   * (game, steam.exe, ...) sends an LXS1 subscribe packet from its own
   * ephemeral port every ~1 s; subscribers not refreshed for 5 s expire.
   * Each update/arrival/removal is sent to all live subscribers immediately,
   * a background thread re-sends connected slots every 500 ms as a heartbeat,
   * and a new subscriber immediately gets the state of all connected slots.
   * All public methods are thread-safe.
   */
  class sender_t {
  public:
    explicit sender_t(std::uint16_t port);
    ~sender_t();

    sender_t(const sender_t &) = delete;
    sender_t &operator=(const sender_t &) = delete;

    /** @return true if the UDP socket was created and bound. */
    bool ok() const {
      return fd >= 0;
    }

    void connect_slot(int slot);
    void disconnect_slot(int slot);
    void update(int slot, const state_t &state);

  private:
    struct slot_t {
      bool connected {};
      state_t state {};
      std::uint32_t seq {};
    };

    struct subscriber_t {
      sockaddr_in addr {};
      std::chrono::steady_clock::time_point last_seen {};
    };

    void send_slot_locked(int slot);
    void send_slot_to_locked(int slot, const sockaddr_in &addr);
    void handle_subscribe_locked(const sockaddr_in &from);
    void expire_subscribers_locked();
    void worker_loop();

    int fd {-1};
    std::mutex mtx;
    std::atomic<bool> stopping {false};
    std::array<slot_t, MAX_SLOTS> slots {};
    std::vector<subscriber_t> subscribers;
    std::thread worker;
  };
}  // namespace platf::xinput_bridge
