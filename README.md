# НИС: промышленная разработка

Тепикин Юрий.

Каждое домашнее задание находится в отдельной ветке и оформлено отдельным pull request в `main`.

| Задание | Ветка |
|---|---|
| tlb | [TLB-Тепикин-Юрий](https://github.com/jefrryss/system-engineering-homework/tree/TLB-%D0%A2%D0%B5%D0%BF%D0%B8%D0%BA%D0%B8%D0%BD-%D0%AE%D1%80%D0%B8%D0%B9) |
| filemapper | [FileMapper-Тепикин-Юрий](https://github.com/jefrryss/system-engineering-homework/tree/FileMapper-%D0%A2%D0%B5%D0%BF%D0%B8%D0%BA%D0%B8%D0%BD-%D0%AE%D1%80%D0%B8%D0%B9) |
| mutex | [Mutex-Тепикин-Юрий](https://github.com/jefrryss/system-engineering-homework/tree/Mutex-%D0%A2%D0%B5%D0%BF%D0%B8%D0%BA%D0%B8%D0%BD-%D0%AE%D1%80%D0%B8%D0%B9) |

## Сборка

Требуется Linux/macOS, CMake >= 3.16 и компилятор C++20.
Переключитесь на ветку нужного задания и выполните:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Собираются только задания, присутствующие в выбранной ветке. Команды запуска и результаты приведены в README соответствующего задания.
