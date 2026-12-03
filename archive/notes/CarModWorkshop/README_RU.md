# CarModWorkshop — мастер аудита новых машин

Пошаговый мастер для подготовки и проверки автомобильных модов NFS Underground. Создаёт отдельную копию входных BIN-файлов, фиксирует SHA-256 и строит отчёт по GEOMETRY, LOD-ссылкам донора и текстурным ключам. Игровые файлы не изменяются.

## Быстрый запуск

Интерактивно, из PowerShell:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "C:\Users\PUBLIC_USER\Documents\Codex\_nfs_research\CarModWorkshop\Start-CarModWorkshop.ps1"

Или передайте параметры:

    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "C:\Users\PUBLIC_USER\Documents\Codex\_nfs_research\CarModWorkshop\Start-CarModWorkshop.ps1" -GameRoot "C:\Games\NFSU Graphics Menu Test" -ArchivePath "D:\Mods\NewCar.zip" -NewCar "NEWCAR" -Donor "SENTRA"

Start-CarModWorkshop.cmd запускает тот же мастер из Проводника. Сессии по умолчанию сохраняются в %LOCALAPPDATA%\CarModWorkshop\sessions.

RAR распакуйте вручную. ZIP или распакованная папка должны содержать ровно одну пару GEOMETRY.BIN и TEXTURES.BIN в одной папке. Если в архиве несколько машин, передайте архив/папку конкретной машины. Каждый BIN ограничен 512 МиБ. EXE-файлы мода мастер не запускает.

## Этапы

1. Проверить GlobalB, папку CARS, выбранного донора, локальный Nikki backend и отсутствие запущенного Speed.exe именно из выбранной папки игры.
2. Проверить имя нового слота и отсутствие строки/папки с таким именем.
3. Скопировать ровно GEOMETRY.BIN и TEXTURES.BIN в отдельную сессию-кандидат.
4. Разобрать таблицу mesh keys и сравнить её с LOD-ссылками деталей донора.
5. Прочитать Nikki-ом текстурные банки; посчитать пересечения с общей базой, дубли и несоответствия длины mip-цепочек.
6. Сохранить session.json, audit-backend.json, texture-mip-issues.json и CHECKLIST_RU.md с SHA-256.
7. Вручную подтвердить базовый кузов, колёса, передние/задние фары, двигатель, стекло, бамперы, материалы и нужные варианты тюнинга.
8. Подготовить отдельный FE CarStore профиль под точную версию Speed.exe.
9. Только после отдельного проверенного установщика ставить машину на тестовую копию и проверять гараж, тюнинг, Quick Race, AI и переключение между машинами.

## Результат

READY_FOR_REVIEW означает, что базовая структура прочитана и кандидат ждёт ручного разбора. Это не означает, что машина готова или установлена. Непокрытые LOD, общие ключи текстур, дубликаты и mip-несоответствия перечисляются как предупреждения; каждый пункт нужно сопоставить с требуемой деталью и материалом.

BLOCKED означает структурный пробел: нет строк деталей донора, mesh keys, читаемых текстур или LOD-ссылок.

Мастер не клонирует CarTypeInfo/DBModelParts, не меняет GlobalB, не патчит Speed.exe и не устанавливает машину. Для нового слота следующий контрольный этап — FE_CATALOG_ADAPTER_REQUIRED. Старый CarArchiveInstaller с параметром --apply не использовать как универсальный установщик.

## Пересборка аудиторского backend

Папка bin содержит AuditBackend.dll, Nikki и все зависимости; храните её целиком. Для пересборки запустите build-audit-backend.cmd. Сборка использует локальные x86 SDK/runtime и response-файл bin\AuditBackend.rsp из корня проекта, затем обновляет backend-lock.json. Перед аудитом мастер проверяет SHA-256 backend и его зависимостей.
