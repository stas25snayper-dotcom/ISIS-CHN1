# Как создать свой GitHub-репозиторий с нуля (Windows)

## Через сайт

1. Войдите в GitHub, нажмите плюс в верхней правой части, выберите New repository (или откройте https://github.com/new).
2. Назовите репозиторий ISIS-CHN1. Владелец — ваш аккаунт. Выберите Private, если преподаватель не требует Public. Не включайте создание README, .gitignore или лицензии: README и .gitignore уже есть в проекте, а добавление лицензии не требуется для первого коммита.
3. Нажмите Create repository.
4. Чтобы загрузить все папки надёжно, используйте Git, а не сам ZIP.

## Через Git

1. Скачайте Git для Windows с https://git-scm.com/download/win, установите с настройками по умолчанию.
2. Распакуйте архив проекта; откройте папку ISIS-CHN1, так чтобы видеть README.md и каталоги chn1_raw, docs, results.
3. Откройте в этой папке Git Bash (правой кнопкой мыши → Open Git Bash here).
4. Проверьте `git --version`. Выполните по одной строке:

```bash
git init -b main
git add .
git status
git commit -m "Initial CHN1 implementation"
git remote add origin https://github.com/stas25snayper-dotcom/ISIS-CHN1.git
git push -u origin main
```

Если Git потребует имя и email, выполните `git config user.name "Ваше имя"` и `git config user.email "ваш email GitHub"`, затем повторите commit. Можно взять noreply-адрес в настройках GitHub → Emails, чтобы не раскрывать личную почту.

При первом push подтвердите вход через браузер. Не передавайте никому пароль или токен.

5. Обновите страницу репозитория. Должны появиться папки и README. Во вкладке Actions проверьте сборку, тесты и job debugger. Скачайте gdb-protocol при успешном завершении.
6. Для локального 600-секундного прогона откройте Actions → CHN1 benchmark → Run workflow → 600 → Run workflow. После завершения скачайте артефакт; это UDP-тест в CI, не физический Ethernet.

Если вы указали другое имя репозитория, используйте его URL вместо приведённого. Репозиторий может быть публичным; не коммитьте личные данные, токены и необработанные дампы памяти.
