# НИС: три задания

1. [TLB: код, результаты эксперимента и график](01-tlb/README.md).
2. [FileMapper: сортировка через mmap и утилиты работы с данными](02-filemapper/README.md).
3. [Mutex: блокирующий мьютекс и эксперимент WaitQueue](03-mutex/README.md).

## Сборка

Требуется Linux/macOS, CMake >= 3.16 и компилятор C++20 с atomic::wait.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Mutex реализован в заголовке: класс `stdlike::Mutex`, методы `Lock()` и `Unlock()`.

Эксперимент с WaitQueue: `./build/mutex_experiment`.
