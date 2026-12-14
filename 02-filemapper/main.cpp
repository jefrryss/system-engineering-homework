#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
[[noreturn]] void Fail(const char* operation) {
  throw std::system_error(errno, std::generic_category(), operation);
}
struct File {
  int fd = -1;
  explicit File(int value) : fd(value) { if (fd < 0) Fail("open"); }
  ~File() { if (fd >= 0) close(fd); }
  File(const File&) = delete;
  File& operator=(const File&) = delete;
};
size_t page_size;
size_t mapped = 0, peak = 0, budget;
class Window {
 public:
  Window(int fd, size_t bytes, size_t capacity) : fd_(fd), bytes_(bytes), capacity_(capacity) {}
  ~Window() { Reset(); }
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;
  int64_t& At(size_t index) {
    const size_t offset = index * sizeof(int64_t);
    if (data_ == MAP_FAILED || offset < start_ || offset >= start_ + length_) {
      Reset();
      start_ = (offset / capacity_) * capacity_;
      length_ = std::min(capacity_, bytes_ - start_);
      const size_t charged = ((length_ + page_size - 1) / page_size) * page_size;
      if (mapped + charged > budget) throw std::logic_error("mapping budget exceeded");
      data_ = mmap(nullptr, length_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, start_);
      if (data_ == MAP_FAILED) Fail("mmap");
      mapped += charged; peak = std::max(peak, mapped);
    }
    return reinterpret_cast<int64_t*>(data_)[(offset - start_) / sizeof(int64_t)];
  }
 private:
  void Reset() {
    if (data_ != MAP_FAILED) {
      munmap(data_, length_); mapped -= ((length_ + page_size - 1) / page_size) * page_size; data_ = MAP_FAILED;
    }
  }
  int fd_; size_t bytes_, capacity_, start_ = 0, length_ = 0;
  void* data_ = MAP_FAILED;
};
size_t Parse(const char* text) {
  size_t value = 0;
  auto result = std::from_chars(text, text + std::strlen(text), value);
  if (result.ec != std::errc{} || *result.ptr != '\0' || value == 0 ||
      value > std::numeric_limits<size_t>::max() / (1024 * 1024))
    throw std::runtime_error("invalid memory limit in MiB");
  return value * 1024 * 1024;
}
}
int main(int argc, char** argv) {
  try {
    if (argc < 2 || argc > 3) throw std::runtime_error("usage: sort_data FILE [LIMIT_MiB]");
    const long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) throw std::runtime_error("cannot determine page size");
    page_size = static_cast<size_t>(page);
    File input(open(argv[1], O_RDWR));
    struct stat info{};
    if (fstat(input.fd, &info) != 0) Fail("fstat");
    if (!S_ISREG(info.st_mode) || info.st_size < 0 || info.st_size % 8 != 0)
      throw std::runtime_error("expected a regular file of binary int64_t values");
    const size_t bytes = static_cast<size_t>(info.st_size), count = bytes / 8;
    budget = argc == 3 ? Parse(argv[2]) : bytes / 10;
    if (count < 2) { std::cout << "Already sorted; peak_mapped_bytes=0\n"; return 0; }
    if (budget < page_size * 3)
      throw std::runtime_error("limit below three OS pages; supply an explicit limit in MiB");
    const size_t run_bytes = (budget / page_size) * page_size;
    const size_t run_items = run_bytes / 8;
    // Сортируем исходные серии без выделения массива в куче.
    for (size_t start = 0; start < count;) {
      const size_t length = std::min(run_items, count - start);
      {
        Window run(input.fd, bytes, run_bytes);
        auto* begin = &run.At(start);
        std::sort(begin, begin + length);
      }
      start += length;
    }
    if (run_items < count) {
      std::string pattern = std::string(argv[1]) + ".merge.XXXXXX";
      std::vector<char> name(pattern.begin(), pattern.end()); name.push_back('\0');
      File temporary(mkstemp(name.data()));
      if (unlink(name.data()) != 0) Fail("unlink temporary");
      if (ftruncate(temporary.fd, info.st_size) != 0) Fail("ftruncate temporary");
      int source = input.fd, destination = temporary.fd;
      const size_t window_bytes = (budget / 3 / page_size) * page_size;
      size_t width = run_items;
      while (width < count) {
        {
          Window left(source, bytes, window_bytes), right(source, bytes, window_bytes);
          Window output(destination, bytes, window_bytes);
          for (size_t start = 0; start < count;) {
            const size_t middle = start + std::min(width, count - start);
            const size_t end = middle + std::min(width, count - middle);
            size_t i = start, j = middle, k = start;
            while (i < middle && j < end) {
              const int64_t a = left.At(i), b = right.At(j);
              if (a <= b) { output.At(k++) = a; ++i; }
              else { output.At(k++) = b; ++j; }
            }
            while (i < middle) { const auto v = left.At(i++); output.At(k++) = v; }
            while (j < end) { const auto v = right.At(j++); output.At(k++) = v; }
            start = end;
          }
        }
        std::swap(source, destination);
        width = width > count / 2 ? count : width * 2;
      }
      if (source != input.fd) {
        Window src(source, bytes, window_bytes), dst(input.fd, bytes, window_bytes);
        for (size_t i = 0; i < count; ++i) { const auto value = src.At(i); dst.At(i) = value; }
      }
    }
    if (fsync(input.fd) != 0) Fail("fsync");
    std::cout << "Sorted " << count << " values; limit_bytes=" << budget
              << "; peak_mapped_bytes=" << peak << '\n';
  } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
