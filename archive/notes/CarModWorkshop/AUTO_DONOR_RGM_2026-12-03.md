# Автоматическое определение основы на копии R.G. Mechanics — 2026-12-03

Целевая игра: `C:\Games\R.G. Mechanics — копия\Need for Speed Underground`. SHA-256 `Speed.exe`: `F83A42734C6D69367DCC75DF99D4AF0DF5027D8F86D5D877168F0D9892A9937F`. Игра не изменялась.

`AutoDonorPlanner.mjs` читает RAR напрямую через установленный UnRAR, извлекает только пару GEOMETRY/TEXTURES во временную папку, вызывает Nikki backend для всех 44 наборов DBModelParts, сопоставляет mesh keys с LOD-ссылками, сворачивает одинаковые клонированные наборы деталей и выводит JSON. Исполняемые файлы модов не извлекаются и не запускаются. Входной каталог машины выбирается автоматически; ручной донор не требуется.

| Архив | Имя из пакета | Определённая основа | Совпадение | Состояние |
|---|---|---|---:|---|
| Mustang GT500 | GT500 | SENTRA | 25/25 | имя уже есть в GlobalB |
| BMW M3 GT2 | BMW_M3_GT2 | LANCER | 46/46 | основа определена |
| BMW M3 v1.0 | BMW | MIATA | 54/54 | основа определена; короткое имя из preset |
| BMW M3 E36 | BMWM3E36_INSTALL | NEON | 115/115 | основа определена; имя требует очистки суффикса |
| Ferrari F430 | F430SPIDER_INSTALL | SENTRA | 123/123 | основа определена; имя требует очистки суффикса |
| Mustang GTR | MUSTANG | IMPREZA | 5/7 | основа определена, два меша не покрыты |
| Hummer H2 | H2 | не требуется для чтения готовых записей | 0/310 | пакет содержит собственные CarTypeInfos/DBModelParts и .end |

Запуск:

`node AutoDonorPlanner.mjs --game "C:\Games\R.G. Mechanics — копия\Need for Speed Underground" --archive "C:\Users\PUBLIC_USER\Downloads\ford_mustang_gt_500_2010.rar" --output "C:\Users\PUBLIC_USER\Documents\Codex\_nfs_research\CarModWorkshop\work\plan.json"`

Это реально выполненный этап автоматического определения основы, а не установщик. Он ещё не переписывает mesh/texture keys, не создаёт новые CarTypeInfo/DBModelParts/FE-строки и не устанавливает машину. Для H2 требуется отдельный импорт собственных записей; `Datamap.Load` на одиночном `H2.bin` возвращает пустые коллекции, то есть этот файл нужно разбирать через формат сериализации Nikki, а не как GlobalB.
