# Лабораторная работа №3 — тестирование программы

## 1. Преднамеренная ошибка

Флаг `--crash-test` вызывает SIGSEGV только в текущем процессе. Сначала соберите отладочную программу:

```bash
cmake -S chn1_raw -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
gdb -nx -q -batch -ex 'set confirm off' -ex 'run --crash-test' -ex bt -ex 'generate-core-file build-debug/core' ./build-debug/chain_poc > results/crash.txt 2>&1
```

## 2. Разбор дампа

```bash
gdb -nx -q -batch -ex bt ./build-debug/chain_poc build-debug/core > results/backtrace.txt 2>&1
```

В стеке ожидаются вызов сигнала и main. Для чтения необходим исходный бинарник, использованный при формировании дампа. Не загружайте сам core в публичный репозиторий: он может содержать данные из памяти процесса.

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

Протокол реально выполненного автоматического теста: [config_tests.txt](config_tests.txt). Сигнал SIGSEGV в дочернем процессе реально проверен (без создания core dump). Логи GDB в среде разработки не сформированы: GDB отсутствовал; команды выше предназначены для повторения на Ubuntu или WSL. Дополнительно в репозитории есть `bash chn1_raw/debug_test.sh` и автоматический job debugger: он сохраняет только текстовые протоколы GDB, временный дамп удаляется. После загрузки на GitHub скачайте артефакт gdb-protocol, если проверка прошла.
