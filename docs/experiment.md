# Матрица эксперимента LLVM IR

Вход каждого прогона — синтетический пример на C. Для всех строк секретом
считается аргумент 0. Анализируем локальный массив фиксированного размера
после записи секретных данных. Проверяем возможный остаток секрета при
возврате из функции или при достижении `llvm.lifetime.end`. Сводка также
показывает другие находки анализатора по каждому уровню оптимизации.

## Основная матрица

Ниже приведён результат локального прогона с Homebrew Clang 23.1.0,
целевая платформа `arm64-apple-darwin25.6.0`. Уровни оптимизации сравниваются
при одинаковой версии компилятора, целевой архитектуре и номере секретного
аргумента.

| Вариант | Исходник и функция | `-O0` | `-O2` | `-O3` |
|---|---|---|---|---|
| Обычный `memset`, базовый вариант | [cleanup_comparison.c](../examples/cleanup_comparison.c), `cleanup_comparison` | `zeroed` | `uncleared_buffer` | `uncleared_buffer` |
| Публичная перезапись байтом `0xAA` | [cleanup_comparison.c](../examples/cleanup_comparison.c), `public_overwrite` | `public_overwrite` | `uncleared_buffer` | `uncleared_buffer` |
| Явное обнуление через `explicit_bzero` | [secret_boundaries.c](../examples/secret_boundaries.c), `clean_on_every_exit` | `zeroed` | `zeroed` | `zeroed` |
| Контроль без очистки | [no_cleanup.c](../examples/no_cleanup.c), `no_cleanup` | `uncleared_buffer` | `uncleared_buffer` | `uncleared_buffer` |

`zeroed` и `public_overwrite` описывают судьбу байтов, ранее помеченных
как секретные, в пределах модели анализатора. `uncleared_buffer` означает,
что хотя бы на одном пути в точке проверки возможен остаток секрета.
`not_observed`, `unknown` и `ambiguous` в сводке требуют отдельного
объяснения. Например, при `not_observed` оптимизация могла удалить
буфер целиком.

Дополнительные платформы, версии Clang и LTO имеют статус «вне основной
матрицы». Вариант C++ с `volatile` остаётся примером для проверки
контрольной суммы. Строки с частичной очисткой и записью нулей в другую
область относятся к отдельным IR-фикстурам (#14).

## Воспроизведение

После сборки анализатора выполните команды из корня репозитория.
Укажите путь к Clang из той же установки LLVM. Каждый запуск использует
новый каталог под `build/`.

```sh
clang_ir="$(brew --prefix llvm)/bin/clang"
results="$(mktemp -d build/ir-matrix.XXXXXX)"

run_case() {
  python3 tools/compare_ir.py "$1" --function "$2" --secret-arg 0 \
    --clang "$clang_ir" --analyzer build/src/keyguard-analyze \
    --output "$results/$2"
}

run_case examples/cleanup_comparison.c cleanup_comparison
run_case examples/cleanup_comparison.c public_overwrite
run_case examples/secret_boundaries.c clean_on_every_exit
run_case examples/no_cleanup.c no_cleanup
```

В каталоге каждой функции находятся `O0.ll`, `O2.ll`, `O3.ll`,
соответствующие CSV, сводка `summary.csv` и файл `run.txt` с версией Clang,
целевой архитектурой и параметрами анализа. Для проверки повторяемости
запустите матрицу ещё раз и сравните состояния буферов и классы находок
по каждой функции и уровню оптимизации.

## План сдачи

Задачи #2, #6, #27 и #30 остаются в плане с уточнёнными критериями для
LLVM IR. Для #2 нужна модель наблюдения на уровне IR, для #6 — версии
Clang и LLVM, целевая архитектура и точные команды, для #27 и #30 —
результаты по уровням оптимизации и воспроизводимый прогон с артефактами.
В план также входят матрица (#3), требования сдачи (#4), проверки диапазонов
(#14), учёт неопределённых результатов в IR (#20), повторяемость (#25),
демонстрация (#37) и комплект сдачи (#38).

| Issues | Статус для сдачи |
|---|---|
| [#15](https://github.com/Artur99M/compiler-key-protection/issues/15) | Вне объёма. Задача про влияние размера буфера на форму машинных инструкций. |
| [#17](https://github.com/Artur99M/compiler-key-protection/issues/17), [#18](https://github.com/Artur99M/compiler-key-protection/issues/18), [#19](https://github.com/Artur99M/compiler-key-protection/issues/19), [#21](https://github.com/Artur99M/compiler-key-protection/issues/21), [#23](https://github.com/Artur99M/compiler-key-protection/issues/23), [#26](https://github.com/Artur99M/compiler-key-protection/issues/26) | Вне объёма. Эти задачи требуют разбора, классификации или ручной сверки дизассемблирования. |
| [#8](https://github.com/Artur99M/compiler-key-protection/issues/8), [#28](https://github.com/Artur99M/compiler-key-protection/issues/28), [#29](https://github.com/Artur99M/compiler-key-protection/issues/29) | Дополнительные эксперименты по LTO, стоимости очистки и влиянию встраивания. Для основной матрицы достаточно `-O0`, `-O2` и `-O3`. |
| [#22](https://github.com/Artur99M/compiler-key-protection/issues/22) | Дополнительный формат отчёта. Комплект сдачи использует CSV. |
