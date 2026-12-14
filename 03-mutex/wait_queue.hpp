#pragma once

#include <chrono>
#include <condition_variable>
#include <list>
#include <mutex>

namespace experiment {

// Учебная очередь ожидания: уведомления до Park не запоминаются.
// В исходных материалах упомянутый wait_queue.hpp отсутствует.
class WaitQueue {
 public:
  void Park() {
    Waiter waiter;
    std::unique_lock lock(mutex_);
    waiters_.push_back(&waiter);
    registered_.notify_all();
    waiter.ready.wait(lock, [&] { return waiter.notified; });
  }

  void WakeOne() {
    std::lock_guard lock(mutex_);
    if (!waiters_.empty()) {
      WakeFront();
    }
  }

  void WakeAll() {
    std::lock_guard lock(mutex_);
    while (!waiters_.empty()) {
      WakeFront();
    }
  }

  // Только наблюдение для эксперимента: дождаться регистрации в Park.
  bool WaitUntilParked(std::chrono::milliseconds timeout) {
    std::unique_lock lock(mutex_);
    return registered_.wait_for(lock, timeout, [&] { return !waiters_.empty(); });
  }

 private:
  struct Waiter {
    std::condition_variable ready;
    bool notified = false;
  };

  // Вызывается только под mutex_. Уведомляем до освобождения mutex_,
  // поэтому ожидающий не уничтожит свой Waiter раньше notify_one.
  void WakeFront() {
    Waiter* waiter = waiters_.front();
    waiters_.pop_front();
    waiter->notified = true;
    waiter->ready.notify_one();
  }

  std::mutex mutex_;
  std::condition_variable registered_;
  std::list<Waiter*> waiters_;
};

}  // namespace experiment
