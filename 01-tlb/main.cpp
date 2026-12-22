#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <new>
#include <random>
#include <stdexcept>
#include <vector>
#include <sys/mman.h>
#include <unistd.h>

namespace {
struct Node { Node* next; };
volatile uintptr_t sink = 0;
struct Region {
  void* data;
  size_t size;
  explicit Region(size_t bytes) : size(bytes) {
    data = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (data == MAP_FAILED) throw std::runtime_error("mmap failed");
#ifdef MADV_NOHUGEPAGE
    madvise(data, size, MADV_NOHUGEPAGE);
#endif
  }
  ~Region() { munmap(data, size); }
};
// Каждый следующий адрес зависит от результата предыдущей загрузки.
[[gnu::noinline]] Node* Chase(Node* node, size_t steps) {
  for (size_t i = 0; i < steps; ++i) node = node->next;
  return node;
}
double Measure(size_t pages, size_t page_size, bool sparse, uint64_t seed) {
  constexpr size_t cache_line = 128;
  const size_t stride = sparse ? page_size : cache_line;
  Region region(pages * stride);
  std::vector<size_t> order(pages);
  std::iota(order.begin(), order.end(), 0);
  std::mt19937_64 random(seed);
  std::shuffle(order.begin(), order.end(), random);
  auto address = [&](size_t i) {
    // Разные смещения по cache line уменьшают конфликты наборов L1D.
    const size_t offset = sparse ? (i % (page_size / cache_line)) * cache_line : 0;
    return reinterpret_cast<Node*>(static_cast<char*>(region.data) + i * stride + offset);
  };
  for (size_t i = 0; i < pages; ++i) {
    auto* node = address(order[i]);
    ::new (node) Node{address(order[(i + 1) % pages])};
  }
  Node* node = Chase(address(order[0]), pages * 8);
  const size_t steps = std::max<size_t>(1000000, pages * 128);
  const auto begin = std::chrono::steady_clock::now();
  node = Chase(node, steps);
  const auto end = std::chrono::steady_clock::now();
  sink = reinterpret_cast<uintptr_t>(node);
  return std::chrono::duration<double, std::nano>(end - begin).count() / steps;
}
}
int main() {
  try {
    const long page = sysconf(_SC_PAGESIZE);
    if (page < 128) throw std::runtime_error("invalid page size");
    for (int warmup = 0; warmup < 20; ++warmup) Measure(1024, page, true, warmup);
    std::cout << "pages,working_set_bytes,page_size,sparse_ns,packed_ns,ratio\n";
    for (size_t pages : {8,16,24,32,48,64,96,128,144,160,176,192,256,384,512,768,1024,1536,2048,3072,4096,6144,8192}) {
      std::vector<double> sparse, packed;
      for (uint64_t sample = 0; sample < 7; ++sample) {
        // Чередуем порядок измерений, чтобы уменьшить систематический дрейф.
        if (sample % 2 == 0) {
          sparse.push_back(Measure(pages, page, true, 42 + sample));
          packed.push_back(Measure(pages, page, false, 42 + sample));
        } else {
          packed.push_back(Measure(pages, page, false, 42 + sample));
          sparse.push_back(Measure(pages, page, true, 42 + sample));
        }
      }
      std::sort(sparse.begin(), sparse.end()); std::sort(packed.begin(), packed.end());
      std::cout << pages << ',' << pages * page << ',' << page << ','
                << sparse[3] << ',' << packed[3] << ',' << sparse[3] / packed[3] << std::endl;
    }
  } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
