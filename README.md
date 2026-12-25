# txte — TextENGINE v2.0

Консольный редактор на C и notcurses. MATRIX: code group.

`./build/txte [файл]`. Ctrl+S — сохранить, Ctrl+O — открыть, Ctrl+Q — выход, Ctrl+E — переход к списку файлов и обратно. Мышь: файлы, код, действия справа.

## Сборка

Нужны компилятор C, make, pkg-config и notcurses.
На NixOS сначала выполните `nix-shell` в каталоге проекта.

    make          # сборка
    ./build/txte  # запуск, выход: Ctrl+Q
    make test     # тесты буфера
    make asan     # сборка и тесты с AddressSanitizer и UBSan
    make clean
