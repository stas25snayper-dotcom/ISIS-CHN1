# Лабораторная работа №3 — тестирование программы

## 1. Преднамеренная ошибка

Флаг `--crash-test` вызывает SIGSEGV только в текущем процессе. Для самостоятельного повторения соберите отладочную программу (результаты сохраните в отдельный каталог):

```bash
cmake -S chn1_raw -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
mkdir -p chain_out/debug_manual
gdb -nx -q -batch -ex 'set confirm off' -ex 'run --crash-test' -ex bt -ex 'generate-core-file chain_out/debug_manual/core' ./build-debug/chain_poc > chain_out/debug_manual/crash.txt 2>&1
```

## 2. Разбор дампа

```bash
gdb -nx -q -batch -ex bt ./build-debug/chain_poc chain_out/debug_manual/core > chain_out/debug_manual/backtrace.txt 2>&1
```

В фактическом протоколе [crash.txt](crash.txt) зарегистрирован SIGSEGV и сохранение core dump. В [backtrace.txt](backtrace.txt) при повторном чтении дампа найден кадр main на строке 41 файла chain_main.cpp, где вызывается std::raise(SIGSEGV). Для чтения необходим исходный бинарник, использованный при формировании дампа. Не загружайте сам core в публичный репозиторий: он может содержать данные из памяти процесса.

## 3. Проверка конфигурации

```bash
./build-debug/chain_poc --config results/original.conf --check-config
./build-debug/chain_poc --config results/custom.conf --check-config
./build-debug/chain_poc --config results/invalid.conf --check-config
./build-debug/chain_poc --config results/missing_eq.conf --check-config
./build-debug/chain_poc --config results/unknown.conf --check-config
./build-debug/chain_poc --config results/absent.conf --check-config
```

Два допустимых файла должны вернуть код 0. Четыре отрицательных случая — код 2. Файл absent.conf специально отсутствует.

## 4. Фаззинг

```bash
ctest --test-dir build-debug -V -R core_and_config_fuzz
```

Тест с фиксированным seed=42 генерирует 5000 допустимых конфигураций с переменными числовыми полями и 5000 отрицательных случаев с десятью разновидностями ошибок, включая повторный ключ, переполнение числа и лишние символы. Данные сверяются с исходными параметрами генератора. Также проверяются кодирование/декодирование, повреждение сообщения и результаты обработки.

Протоколы выполненных тестов: [config_tests.txt](config_tests.txt) и [ctest.txt](ctest.txt). После загрузки кода на GitHub CI-проверка успешно завершилась: 5000 допустимых конфигураций приняты, 5000 ошибочных отклонены; CTest — 2 из 2 (100%), 9,93 с.

## Итоги лабораторной №3

| Пункт | Результат | Протокол |
|---|---|---|
| Преднамеренный SIGSEGV | Пройден | [crash.txt](crash.txt) |
| Формирование core dump и чтение стека | Пройден | [backtrace.txt](backtrace.txt) |
| Проверка 2 корректных и 4 ошибочных конфигураций | Пройдена | [config_checks.txt](config_checks.txt) |
| Генеративное тестирование 10 000 конфигураций | Пройдено | [ctest.txt](ctest.txt) |

Запуск CHN1 build and tests #2, коммит 9b505fd, завершён успешно за 49 с; сценарии test и debugger отмечены зелёными галочками. В GDB появились предупреждения о недоступных исходниках glibc и непрочитанной секции памяти, но сохранение и последующее чтение дампа состоялись. В репозитории сохранены только текстовые протоколы GDB, сам дамп удалён скриптом. Подробнее — [проверка артефактов CI](ci_verification.md).
