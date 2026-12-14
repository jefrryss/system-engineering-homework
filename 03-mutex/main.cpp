#include "mutex.hpp"
#include "wait_queue.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <latch>
#include <thread>
#include <vector>

using namespace std::chrono_literals;

namespace {

// Намеренно ошибочный вариант: заменены только wait/notify.
// Два latch фиксируют момент между проверкой state_ и Park().
class NaiveMutex {
 public:
  NaiveMutex(std::latch& gap_reached, std::latch& allow_park)
      : gap_reached_(gap_reached), allow_park_(allow_park) {}

  void Lock() {
    uint32_t expected = 0;
    if (state_.compare_exchange_strong(expected, 1, std::memory_order_acquire,
                                      std::memory_order_relaxed)) {
      return;
    }
    while (state_.exchange(2, std::memory_order_acquire) != 0) {
      gap_reached_.count_down();
      allow_park_.wait();
      queue_.Park();
    }
  }

  void Unlock() {
    if (state_.exchange(0, std::memory_order_release) == 2) {
      queue_.WakeOne();
    }
  }

  experiment::WaitQueue& Queue() { return queue_; }

 private:
  std::atomic<uint32_t> state_{0};
  experiment::WaitQueue queue_;
  std::latch& gap_reached_;
  std::latch& allow_park_;
};

bool LostWakeupExperiment() {
  std::latch gap_reached{1}, allow_park{1};
  NaiveMutex mutex(gap_reached, allow_park);
  std::atomic<bool> acquired{false};
  mutex.Lock();
  std::thread waiter([&] {
    mutex.Lock();
    acquired.store(true, std::memory_order_release);
    mutex.Unlock();
  });

  gap_reached.wait();
  mutex.Unlock();  // WakeOne видит пустую очередь, уведомление теряется.
  allow_park.count_down();
  if (!mutex.Queue().WaitUntilParked(5s)) {
    // Не оставляем joinable-поток при ошибке стенда; main завершит процесс.
    std::cerr << "WaitQueue experiment: waiter did not register\n";
    std::exit(1);
  }
  // Park уже зарегистрировал ожидание. Мьютекс свободен, но поток спит.
  const bool lost = !acquired.load(std::memory_order_acquire);
  std::cout << "Naive WaitQueue mutex: "
            << (lost ? "lost wakeup reproduced" : "unexpected acquisition") << '\n';

  // Спасательное уведомление только после фиксации результата, чтобы
  // демонстрация ошибки завершалась сама и не оставляла зависший поток.
  mutex.Queue().WakeAll();
  waiter.join();
  return lost && acquired.load(std::memory_order_acquire);
}

bool AtomicWaitExperiment() {
  std::atomic<uint32_t> state{2};
  std::latch gap_reached{1}, allow_wait{1};
  std::atomic<bool> returned{false};
  std::thread waiter([&] {
    gap_reached.count_down();
    allow_wait.wait();
    state.wait(2, std::memory_order_relaxed);
    returned.store(true, std::memory_order_release);
  });
  gap_reached.wait();
  state.store(0, std::memory_order_release);
  state.notify_one();  // Тот же порядок: уведомление ДО вызова wait.
  allow_wait.count_down();
  waiter.join();  // wait увидит значение 0 и не заблокируется.
  std::cout << "atomic::wait: returned after notification before wait\n";
  return returned.load(std::memory_order_acquire);
}

bool VerifyMutex() {
  stdlike::Mutex mutex;
  uint64_t counter = 0;
  constexpr int workers = 8, iterations = 20000;
  std::latch start{workers};
  std::vector<std::thread> threads;
  for (int i = 0; i < workers; ++i) {
    threads.emplace_back([&] {
      start.count_down();
      start.wait();
      for (int j = 0; j < iterations; ++j) {
        mutex.Lock();
        ++counter;
        mutex.Unlock();
      }
    });
  }
  for (auto& thread : threads) thread.join();
  std::cout << "Actual Mutex: counter=" << counter
            << ", expected=" << workers * iterations << '\n';
  return counter == workers * iterations;
}

}  // namespace

int main() {
  const bool lost_wakeup = LostWakeupExperiment();
  const bool atomic_wait = AtomicWaitExperiment();
  const bool mutex = VerifyMutex();
  return lost_wakeup && atomic_wait && mutex ? 0 : 1;
}
