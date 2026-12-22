#pragma once
#include <atomic>
#include <cstdint>

namespace stdlike {
// 0: свободен; 1: захвачен; 2: захвачен, возможны ожидающие.
class Mutex {
 public:
  void Lock() noexcept {
    uint32_t expected = 0;
    if (state_.compare_exchange_strong(expected, 1, std::memory_order_acquire,
                                      std::memory_order_relaxed)) {
      return;
    }
    while (state_.exchange(2, std::memory_order_acquire) != 0) {
      state_.wait(2, std::memory_order_relaxed);
    }
  }
  void Unlock() noexcept {
    if (state_.exchange(0, std::memory_order_release) == 2) {
      state_.notify_one();
    }
  }
 private:
  std::atomic<uint32_t> state_{0};
};
}  // namespace stdlike
