# Mustang: точная изоляция текстурного банка — 02.12.2026

## Состояние

Кандидат установлен в тестовую игру 02.12.2026. Пользователь запустил `InstallMustangRawTextureIsolation.dll Install` и получил `INSTALL_OK B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12`. Независимое чтение `C:/Games/NFSU Graphics Menu Test/CARS/MUSTANG/TEXTURES.BIN` подтвердило SHA-256 `B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12` и размер 1 580 288 байт. Прежний архив имел SHA-256 `F817E0C80E60FF813A1C0BE0853EF1A2C3C9C32476F7D700A5B054BB767A6814`. Новый файл `artifacts/Mustang/TEXTURES.raw-isolated.BIN`: `B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12`. GEOMETRY.BIN, GlobalB.lzc и ASI в этом кандидате не меняются. Speed.exe: `35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F`.

## Причина и данные дампа

Дамп `Speed.exe.30028.dmp` фиксирует `0xC0000005` на `0x00407FC0` (`rep movsd`): источник `0x0FACF000` недоступен. Два предыдущих дампа падали на `0x0040F1EB` при чтении освобождённой текстуры (`EDI=AAAAAAAA/EEEEEEEE`). Все три вылета произошли на прежнем Mustang TEXTURES.BIN. Новый кандидат ещё не проверен в игре.

Меш колеса `B42CABE7` присутствует. В дампе его Solid `0x0F879190`, таблица текстур по `Solid+0x2C = 0x0F879248`. Ключи `64C3C374` (обод) и `967CC303` (шина) оба разрешились в `TextureInfo 0x0CFB0EC0` с именем `DEFAULTALPHA`; поле `+0x24 = 66994F4A` равно значению по `0x0078A4E0`. Это объясняет невидимое колесо при ненулевом Solid. Старый `ModelAssemblyProbe.cpp` читает таблицу по `Solid+0x38`, поэтому его `TEXTURE key=00000000` недостоверны.

Третий TPK-банк старой сборки был вставлен со смещением `0xBB400`, но 120 абсолютных смещений в `0x33310003` остались рассчитанными от нуля. Первый источник пикселей указывал на `0x5880`, а должен был указывать на `0xC0C80`. Поэтому его первая текстура после вставки читалась как 2272 байта вместо исходных 4096. Предыдущий кандидат из коммита `f3f479a` повторно сериализовал этот банк; его DDS не совпали побайтно с источником. **Не устанавливать `TEXTURES.isolated.BIN` через `Install-MustangTextureIsolation.ps1`.**

## Байтовый генератор

`NikkiInspect/BuildMustangRawIsolatedBank.cs` берёт точные файлы Mustang и штатной Sentra (`TEXTURES.BIN` Sentra SHA-256 `DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090`). Он сохраняет первые два банка Mustang до `0xBB400`, исправляя путь и хэш первого банка `CARTEXTURES.tpk` на `Global/Art/Cars/MUSTANG/MUSTANG_Textures.tpk`. Третий банк копируется из сырых байтов Sentra. В его 120 строках `0x33310003` смещения пикселей увеличиваются на `0xBB400`; путь и хэш банка становятся `Global/Art/Cars/MUSTANG/MUSTANG_Extras.tpk`. Для 22 ключей, занятых в Mustang, меняются имя и три экземпляра ключа в `0x33310002/03/04`, сохраняя сортировку. Остальные 98 ключей и пиксели сохраняются. В самих файлах используются обратные слэши в путях TPK.

| Индекс Sentra | Старый ключ | Новый ключ | Новое имя |
| ---: | --- | --- | --- |
| 0 | `0X26E7D04` | `0X20E6F98` | `MST_DUP_000_I0XCEFP` |
| 1 | `0X760BC17` | `0X5D1C73D` | `MST_DUP_001_QB4IWKA` |
| 2 | `0X7818A51` | `0X8996581` | `MST_DUP_002_YRDSG76` |
| 5 | `0XD2BCF3D` | `0XF88AC29` | `MST_DUP_005_DP1Y9RR` |
| 7 | `0X1122A2DC` | `0X11BB75C3` | `MST_DUP_007_UND94QN` |
| 10 | `0X145A9ACE` | `0X16ECC2E2` | `MST_DUP_010_LC68XIZ` |
| 13 | `0X1C59279E` | `0X1CB67402` | `MST_DUP_013_QT2YJOL` |
| 15 | `0X1DFBB359` | `0X1DCAC947` | `MST_DUP_015_Y1NBLYY` |
| 17 | `0X2144AA59` | `0X215B7F8B` | `MST_DUP_017_V2BV30W` |
| 20 | `0X25D601BE` | `0X259C0C82` | `MST_DUP_020_ES8CALW` |
| 24 | `0X351DDF69` | `0X3294924B` | `MST_DUP_024_SUB57RT` |
| 37 | `0X52E279B2` | `0X52D6BBBF` | `MST_DUP_037_8FCUPT2` |
| 39 | `0X5494F4C7` | `0X5685307A` | `MST_DUP_039_8QS07TN` |
| 46 | `0X6D22A0DB` | `0X6BA7D3C6` | `MST_DUP_046_JT64EO7` |
| 70 | `0X9CF2BA76` | `0X9D99439D` | `MST_DUP_070_JFIKPA8` |
| 77 | `0XA43D9817` | `0XA3C4A54E` | `MST_DUP_077_J53A75X` |
| 86 | `0XB2F1517B` | `0XB2F91355` | `MST_DUP_086_4ACOOQ7` |
| 90 | `0XBF5AA0B3` | `0XBFDEF601` | `MST_DUP_090_GG8GLGO` |
| 96 | `0XCC35610E` | `0XCC771D7B` | `MST_DUP_096_L2QKPF3` |
| 98 | `0XD318CBD2` | `0XD403B61A` | `MST_DUP_098_EKE59HU` |
| 113 | `0XEFF5147C` | `0XEEC40EFC` | `MST_DUP_113_OI7BZ2Q` |
| 114 | `0XEFF514E1` | `0XF19EE14F` | `MST_DUP_114_QD8F6BU` |

После генерации Nikki повторно прочитала три банка: 148 различных ключей, отсортированный индекс третьего банка, корректный хэш каждого нового имени. **Data и DDS всех 148 текстур побайтно совпали с исходниками.** Размер нового файла 1 580 288 байт. Это проверка структуры и данных, не доказательство рендера в игре.

## Установщик без Проводника

`CarStoreAddonPrototype/InstallMustangRawTextureIsolation.cs` собран в `artifacts/Mustang/InstallMustangRawTextureIsolation.dll` (SHA-256 `2887423D32D1B5FE7C2239C6E1CA1C0B35054861B29E00C5D616B998D4B362EB`). `Check` на текущей игре завершился `CHECK_OK pending=1`. Установщик сверяет SHA-256 игры и обоих архивов, требует закрытый Speed.exe, создаёт stage в той же папке, выполняет `File.Replace` и сверяет установленный хэш. `Rollback` возвращает точный `TEXTURES.with-headlight.BIN`.

Команда при закрытой игре:

```powershell
& "C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research/dotnet-x86/dotnet.exe" "C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research/CarStoreAddonPrototype/artifacts/Mustang/InstallMustangRawTextureIsolation.dll" Install
```

Для отката заменить `Install` на `Rollback`. До установки прямой запуск из песочницы получил `Access denied` при создании stage в `C:/Games/NFSU Graphics Menu Test/CARS/MUSTANG`, даже после `request_permissions`; повышенный запуск автоматически отклонён политикой среды. Пользователь выполнил тот же установщик в своём PowerShell, после чего файл в игре совпал с кандидатом побайтно по SHA-256. GEOMETRY.BIN, GlobalB.lzc и ASI этим установщиком не менялись.

## Игровая проверка

В выборе машин проверить Mustang (колёса, фары, двигатель), переход на Sentra и стартовую Acura, затем MINI и Honda. Потом выполнить короткую гонку на Mustang и Honda. При вылете сопоставить время с новым `NFSUGraphicsMenu.log`, `ModelAssemblyProbe.log` и дампом. Появление колёс и устранение вылетов пока **не подтверждены**.

Git-история сохранена в `C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research_git_admin`, поскольку основная `.git` запрещает создание `index.lock` процессу песочницы. Коммиты оттуда ещё не перенесены в основную `.git`.
