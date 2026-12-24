#pragma once

#include <atomic>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace butir::tools {

// Calls work(0) to work(count - 1) on 4 threads. After an error it stops and throws it.
template <typename Work>
void runInParallel(int count, Work work) {
  constexpr int kThreads = 4;
  std::atomic<int> next = 0;
  std::exception_ptr error;
  std::mutex errorLock;
  std::vector<std::thread> threads;
  for (int i = 0; i < kThreads; ++i) {
    threads.emplace_back([&] {
      for (int index = next++; index < count; index = next++) {
        try {
          work(index);
        } catch (...) {
          const std::lock_guard lock{errorLock};
          if (!error) error = std::current_exception();
          next = count;
        }
      }
    });
  }
  for (std::thread& thread : threads) thread.join();
  if (error) std::rethrow_exception(error);
}

}
