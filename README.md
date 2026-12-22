# НИС: промышленная разработка

Каждое домашнее задание находится в отдельной ветке и оформлено отдельным pull request в `main`.

| Задание | Ветка |
|---|---|
| tlb | [tlb](https://github.com/jefrryss/system-engineering-homework/tree/tlb) |
| filemapper | [filemapper](https://github.com/jefrryss/system-engineering-homework/tree/filemapper) |
| mutex | [mutex](https://github.com/jefrryss/system-engineering-homework/tree/mutex) |

## Сборка

Требуется Linux/macOS, CMake >= 3.16 и компилятор C++20.
Переключитесь на ветку нужного задания и выполните:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Собираются только задания, присутствующие в выбранной ветке. Команды запуска и результаты приведены в README соответствующего задания.
