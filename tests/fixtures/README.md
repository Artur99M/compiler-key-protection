# Контрольные примеры LLVM IR

В таблице указаны ожидаемые находки и ограничения при анализе с
`--secret-arg 0`. Для `secret_cond` отдельный тест также проверяет аргумент
№ 1. В этом случае отчёт пуст.

## Нумерованные фикстуры

| Файл | Функция | Ожидаемые записи |
|---|---|---|
| `01_secret_branch.ll` | `secret_cond` | `secret_branch` |
| `02_public_branch.ll` | `public_cond` | Нет записей |
| `03_secret_switch.ll` | `secret_switch` | `secret_switch` |
| `04_secret_index.ll` | `secret_index` | `secret_address` |
| `05_secret_store_address.ll` | `secret_store` | `secret_address` |
| `06_arith_compare.ll` | `arith_compare` | `secret_branch` |
| `07_select.ll` | `select_secret` | `secret_select`, `secret_branch` |
| `08_loop_phi.ll` | `loop_phi` | `secret_branch` |
| `09_local_memory.ll` | `local_memory` | `secret_branch` |
| `10_unknown_call.ll` | `call_unknown` | `unknown_call`, `secret_branch` |
| `11_external_store.ll` | `secret_to_external` | `unsupported_memory_access` |
| `12_inline_asm.ll` | `asm_secret` | `inline_asm`, `secret_branch` |
| `13_public_call.ll` | `call_public` | Нет записей |
| `14_secret_index_local.ll` | `secret_index_local` | `secret_address`, `secret_branch` |
| `15_invoke_secret.ll` | `invoke_secret` | `unknown_call`, `secret_branch` |
| `16_memcpy_local.ll` | `memcpy_secret` | `secret_branch` |
| `17_cast_chain.ll` | `cast_chain` | `secret_branch` |
| `18_inttoptr_address.ll` | `inttoptr_address` | `secret_address` ×2 |

## Дополнительные фикстуры

| Файл | Дополнительные сценарии |
|---|---|
| `propagation.ll` | Подсказки LLVM, векторы, косвенные обращения и операции заполнения памяти |
| `interprocedural.ll` | Прямые и рекурсивные вызовы, передачу помеченной памяти |
| `secret_operations.ll` | Выбор значения, косвенный вызов, секретную длину и запись через параметр |
| `boundaries.ll` | Очистку буфера, вывод, размер выделения и маску доступа к памяти |

## Запуск

После сборки с GoogleTest CTest показывает каждый из 17 сценариев
`ChecksNumberedFixtures` отдельно. Имя записи заканчивается именем
проверяемой функции. Из корня репозитория можно посмотреть список и запустить
все 17 сценариев.

```sh
ctest --test-dir build -N -R ChecksNumberedFixtures
ctest --test-dir build --output-on-failure -R ChecksNumberedFixtures
```

Одну фикстуру можно проверить напрямую через анализатор.

```sh
build/src/keyguard-analyze tests/fixtures/04_secret_index.ll --function secret_index --secret-arg 0
```
