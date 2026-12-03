# Защита криптографических ключей на уровне компилятора

Курсовой проект по дисциплине «Защита информации». `keyguard-analyze` принимает текстовый LLVM IR (`input.ll`), имя функции
(`--function`), номер секретного аргумента с нуля (`--secret-arg`) и
необязательный путь к CSV (`--csv`). Пути с пробелами поддерживаются.
Успешный анализ возвращает код 0 независимо от наличия находок; ошибки входа,
загрузки или записи CSV возвращают ненулевой код. Значения параметров можно
задавать и в форме `--function=имя`, `--secret-arg=0`; `--help` печатает
справку. Номер аргумента принимается только неотрицательным десятичным числом.

Контрольные IR-примеры и их ожидаемые результаты описаны в
`tests/fixtures/README.md`. Например:

```sh
build/src/keyguard-analyze tests/fixtures/01_secret_branch.ll \
  --function secret_cond --secret-arg 0 --csv findings.csv
```

## Тесты

`cli-checks` проверяет командную строку, диагностику и CSV. При наличии GoogleTest
`test-analysis` проверяет находки на контрольных IR-функциях, а `test-reporting`
проверяет экранирование полей CSV. Тесты `*_checksum` сравнивают результаты
четырёх вариантов очистки. Команда `ctest -N` из каталога сборки показывает
доступные тесты.

## Примеры анализа

В [secret_boundaries.c](examples/secret_boundaries.c) можно сравнить два пути
выхода. В `clean_on_success` ранний возврат обходит очистку, поэтому в отчёте
появляется `uncleared_buffer`. В `clean_on_every_exit` буфер очищается до
возврата. Для получения IR используйте Clang из той же установки LLVM, что и
при сборке анализатора.

```sh
clang -O0 -S -emit-llvm examples/secret_boundaries.c -o build/boundaries.ll
build/src/keyguard-analyze build/boundaries.ll --function clean_on_success --secret-arg 0
build/src/keyguard-analyze build/boundaries.ll --function clean_on_every_exit --secret-arg 0
```

В том же файле `output_byte` показывает вывод секретных данных,
`output_count` — вывод публичных данных с секретной длиной, а `allocate_slots`
— выделение памяти секретного размера. В [secret_operations.c](examples/secret_operations.c)
есть выбор указателя на функцию, косвенный вызов, копирование и запись секрета через параметр.
В [read_slot.ll](examples/read_slot.ll) показано чтение по секретному индексу.
Для векторной маски подготовлен готовый LLVM IR:

```sh
build/src/keyguard-analyze examples/masked_access.ll --function read_lanes --secret-arg 0
```

### Примеры очистки буфера

Примеры очистки в `examples/` заполняют общий тестовый буфер из 32 байтов
значениями от 1 до 32 и вычисляют их сумму. После последнего чтения
`memset_example` вызывает обычный `memset`, `volatile_example` записывает
нули побайтно через `volatile`, а `control_example` пропускает очистку.
Программа `explicit_example` использует `explicit_bzero` или `memset_s`
в зависимости от доступности. Если оба API отсутствуют, CMake выводит
`unsupported` и собирает остальные варианты.

Каждая программа печатает заранее вычисленную сумму `528`.
Сценарий `tests/check_checksum.cmake` запускает каждый доступный пример
и проверяет код завершения и точный вывод. Чтобы проверить
полезный результат всех доступных вариантов после сборки, выполните
`(cd build && ctest -R _example_checksum --output-on-failure)`.

### Примеры анализа цепочки вызовов

Оба примера используют цепочку `call → g → f`. При компиляции с `-O0`
анализатор находит `secret_branch` в `f` для `branch_in_f.c` и в `call`
для `branch_in_call.c`. Чтобы проверить оба примера после сборки:

```sh
for fn in f call; do
  clang -O0 -S -emit-llvm "examples/branch_in_${fn}.c" -o "build/branch_in_${fn}.ll"
  build/src/keyguard-analyze "build/branch_in_${fn}.ll" \
    --function call --secret-arg 0 --csv "build/branch_in_${fn}.csv"
done
```

## Структура каталогов

- `src/analysis/` — модель секретности, обход и обнаружение зависимостей
  (`Analysis.h/.cpp`), структуры результата (`AnalysisResult.h/.cpp`).
- `src/compiler/` — загрузка модуля и проверка входа через LLVM API.
- `src/reporting/` — вывод в консоль и запись CSV.
- `tests/` — модульные тесты (`test_analysis.cpp`, `test_reporting.cpp`) и
  контрольные IR-примеры (`tests/fixtures/*.ll`).

## Материалы и задачи

- [Открытые задачи проекта](https://github.com/Artur99M/compiler-key-protection/issues)
- [Перечень задач и критерии приёмки](issues.tsv)
- [Научные статьи и русскоязычные материалы](research-materials.zip)
- [Рабочая программа дисциплины](Правила%20игры%20ЗИ.pdf)
