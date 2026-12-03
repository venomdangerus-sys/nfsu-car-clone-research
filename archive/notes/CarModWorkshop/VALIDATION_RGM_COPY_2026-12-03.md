# Проверка CarModWorkshop на копии R.G. Mechanics — 2026-12-03

## Цель и безопасность

- Игра: C:\Games\R.G. Mechanics — копия\Need for Speed Underground
- GlobalB.lzc SHA-256: 03BB61BE17B0E4A23F922753B18C1E0F875FD2833D2702B30C092CC4EEE4F026 (2,620,940 байт)
- Проверенная версия мастера: коммит 5c5b7c0.
- Speed.exe этой копии был закрыт во время аудита.
- Из каждого RAR извлекались только GEOMETRY.BIN и TEXTURES.BIN в отдельную временную папку. NFS-CfgInstaller.exe и прочие EXE не запускались и не извлекались.
- Во всех семи прогонах мастер сообщил: игровых файлов не устанавливал и не менял.
- Детальные отчёты и временные манифесты: %TEMP%\CarModWorkshop-RG-20261203-174824\reports

## Результаты

| Архив из Downloads | Донор для сравнения | GEOMETRY записи / уникальные ключи | Пересечение LOD донора | Текстуры | Совпавшие/дубли ключи | Mip проблемы | Статус |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- |
| ford_mustang_gt_500_2010.rar | COUPE | 25 / 25 | 0 / 7 | 8 | 0 / 0 | 8 | READY_FOR_REVIEW |
| allnfs.ru_bmw_m3_gt2_u1.rar | SKYLINE | 49 / 46 | 0 / 426 | 6 | 0 / 0 | 6 | READY_FOR_REVIEW |
| allnfs.ru_NFS-U_BMW_M3_v1.0.rar | SKYLINE | 54 / 54 | 0 / 426 | 7 | 0 / 0 | 7 | READY_FOR_REVIEW |
| nfs.com.ru_bmw_m3_e36_nfsu.rar | NEON (папка модели в архиве NEON) | 115 / 115 | 115 / 426 | 10 | 0 / 0 | 10 | READY_FOR_REVIEW |
| nfs.com.ru_ferrari_f430_spider_u1.rar | SENTRA (папка модели в архиве SENTRA) | 123 / 123 | 123 / 426 | 10 | 0 / 0 | 10 | READY_FOR_REVIEW |
| nfs.com.ru_ford_mustang_gtr.rar | IMPREZA (папка модели в архиве IMPREZA) | 7 / 7 | 5 / 426 | 6 | 0 / 0 | 2 | READY_FOR_REVIEW |
| nfsaddons.com__1795666341_H2U1.rar | SUV | 310 / 310 | 0 / 7 | 62 | 0 / 0 | 0 | READY_FOR_REVIEW |

READY_FOR_REVIEW означает, что данные разобраны и ждут ручной сверки; это не разрешение на установку. Пересечение LOD ключей показывает точные совпадения с каталогом выбранного донора и полезно для оценки переиспользования его строк. У самостоятельной машины могут быть собственные ключи, но тогда их нужно полностью и явно связать с новой DBModelParts/CarTypeInfo записью.

## SHA-256 входов

Значения хэшей скачанного архива, а также двух извлечённых файлов модели:

| Архив | Архив SHA-256 | GEOMETRY.BIN SHA-256 | TEXTURES.BIN SHA-256 |
| --- | --- | --- | --- |
| ford_mustang_gt_500_2010.rar | 0F25607A9DF60F2B4B223BA3AE2E4C33FB2C15E6FBABF49046508BC89AF76CDE | 65BF6FA5B4ADDDFD3AC957B2F3D4E00D30EA025EE66212A4F52814413DACCD8A | E68087C7F7F9E75546C237DC6A86B4379683AC409E85108D5AE4921D6ABA833C |
| allnfs.ru_bmw_m3_gt2_u1.rar | 12D30C38E4FE1902C3DC091E785FDF63B690E7331379059C5B7D972BC288453D | C072093C2B88E7B7BDF623C2ED2FB772DD02F6F72AFCE9AFF8A71286A3156124 | AB1D11C82DE95E96A8156A98944B596EABB01DC9D48C35916084C75FBBEF7CA2 |
| allnfs.ru_NFS-U_BMW_M3_v1.0.rar | F3E59B55DEF8EEA3700A27844672704CE2CCE6BE31A92267CFCE4AC2D17D387D | 97DECFFA4CB2A8EDA06C35B230A0CB468DFA979AE042C10D43C0590877680970 | F8087AEF6B618951171B348ECB78F454A08AFCB5E82887E070456B89EFDA9572 |
| nfs.com.ru_bmw_m3_e36_nfsu.rar | B7CE7F2E2738554C5D5F7A3EFC19113B0E5DD83562C7BD6EF8AEACE84627605D | E5E2E2EF3C2E6162777E0BDF716356C10F01E7DCDDD68A2D4ECB2E4F69A1BA43 | DF4482068D19E8D6BB0507D137DF377E7DD5E92A6E839CBF4C4518CF19D034D6 |
| nfs.com.ru_ferrari_f430_spider_u1.rar | F4FC239E8B76B9F38DBF42078D159A211BAC1B81C97BC25BF09D2845EA7D1AB2 | 6D5E80B6CB926A743586DEE8C77556606F3E6AAAD664F6AEA335D0D81B17CAD8 | EE50BC6E839A72043113B3CD212342BA8D29C154FDAFA30C72D2FD51262E6F37 |
| nfs.com.ru_ford_mustang_gtr.rar | 2803A726F65FCE2C61AFCA2DC9D4BF001CDF037F3EA7C4408DA817FA4FD1BE7C | 32AD5C9E875CA7C7878675B1F61628837007F3199822F1039E1B693FA27C13B7 | 31BE924FB047881D866CAAC8EC86A8FA9ECA633B2318C75CA4BBC815BDC161BE |
| nfsaddons.com__1795666341_H2U1.rar | 0C746AF95877147EA7B836CC7A460331450150D2B9B0DD7BC6E437F7D1BF855C | FCC6DC5B6DB24B0534A3ADA147839341363D18E6E32EEAF30A1E1C37ED124279 | 9DF36BEE43D3156EA391BE02AF6EA9208F56C1C366822F7DE164286041744984 |

## Что показал тест и чего мастер пока не умеет

Мастер успешно обработал пары BIN семи реальных архивных машин на каталоге указанной установки. Все отчёты показали ноль пересечений ключей текстур и ноль групп дублирующихся ключей; шесть архивов выявили mip-несоответствия. Для трёх моделей совпали некоторые mesh keys выбранных доноров, для остальных точных совпадений не было.

Это не проверка игрового отображения и не установка. Мастер пока не читает .u1car, CarTypeInfos, DBModelParts, логотипы производителя/модели, физику и установочные пакеты. Архив H2 содержит отдельные CarTypeInfos\H2.bin и DBModelParts\H2.bin, но этот прогон ограничивался двумя BIN ресурсами и эти каталоговые файлы не проверял. Следующий этап программы — анализировать такие записи и строить полное соответствие ключей до любого генератора установщика.
