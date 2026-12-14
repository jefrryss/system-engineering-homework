#include <charconv>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
int main(int argc, char** argv) {
  try {
    if (argc < 3) throw std::runtime_error("usage: data_tool generate FILE COUNT | check FILE");
    const std::string command = argv[1];
    if (command == "generate" && argc == 4) {
      uint64_t count = 0;
      auto parsed = std::from_chars(argv[3], argv[3] + std::strlen(argv[3]), count);
      if (parsed.ec != std::errc{} || *parsed.ptr) throw std::runtime_error("invalid count");
      std::ofstream out(argv[2], std::ios::binary | std::ios::trunc);
      std::mt19937_64 random(42);
      std::uniform_int_distribution<int64_t> distribution;
      // Полный диапазон int64_t, включая отрицательные числа.
      distribution = decltype(distribution)(INT64_MIN, INT64_MAX);
      for (uint64_t i = 0; i < count; ++i) {
        const int64_t value = distribution(random);
        out.write(reinterpret_cast<const char*>(&value), sizeof(value));
        if (!out) throw std::runtime_error("write failed");
      }
      out.close(); if (!out) throw std::runtime_error("close failed");
    } else if (command == "check" && argc == 3) {
      std::ifstream in(argv[2], std::ios::binary);
      if (!in) throw std::runtime_error("open failed");
      int64_t previous = 0, value = 0; bool first = true; uint64_t count = 0;
      while (in.read(reinterpret_cast<char*>(&value), sizeof(value))) {
        if (!first && previous > value) throw std::runtime_error("not sorted");
        previous = value; first = false; ++count;
      }
      if (!in.eof() || in.gcount() != 0) throw std::runtime_error("invalid file or read error");
      std::cout << "OK: " << count << " sorted values\n";
    } else throw std::runtime_error("invalid arguments");
  } catch (const std::exception& e) { std::cerr << e.what() << '\n'; return 1; }
}
