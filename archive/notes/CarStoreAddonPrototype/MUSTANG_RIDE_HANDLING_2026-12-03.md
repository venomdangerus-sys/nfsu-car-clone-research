# Mustang: ещё 4 см посадки и +20% управляемости — 2026-12-03

## Запрос и рабочая основа

После исправления логических смещений текстур пользователь сообщил «Ура, ты сделал это» и попросил ещё скорректировать высоту крепления колёс на4 см, а базовую управляемость повысить на20%. Подтверждение относится к результату Mustang; полное прохождение гонки отдельно не заявлено.

Исходная рабочая база GlobalB.front-fitment.lzc: F23AAEE712E3DAF0F14218192906AA431DF9062662254E8F115CC3C696D57276. Она уже содержит предыдущую поправку4 см. Новая поправка добавляет ещё4 см в том же направлении, суммарно8 см относительно исходной калибровки Commodore. Это сдвиг центра колеса относительно кузова; абсолютный дорожный просвет зависит также от модели, шин и подвески.

Пользователь подтвердил закрытие игры перед установкой. Speed.exe помощник не запускает.

## Точные поля

CarTypeInfo MUSTANG: индекс40, model key07560F1E, начало записи GlobalB001F6DE0, размерC90h.

| Поле | Смещение в записи | До | После |
| --- | --- | ---: | ---: |
| WHEEL_FRONT_LEFT.RideHeight | +128h | .10632 | .06632 |
| WHEEL_FRONT_RIGHT.RideHeight | +158h | .10632 | .06632 |
| WHEEL_REAR_RIGHT.RideHeight | +188h | .10106 | .06106 |
| WHEEL_REAR_LEFT.RideHeight | +1B8h | .10106 | .06106 |
| PVEHICLE.InitialHandlingRating | +270h | 2 | 2.4 |
| BASE_TIRES.DynamicGripScale | +1ECh | 1.8 | 2.16 |
| BASE_TIRES.SteeringResponse | +1F0h | 1.3 | 1.56 |
| STREET_TIRES.DynamicGripScale | +6CCh | 1.85 | 2.22 |
| STREET_TIRES.SteeringResponse | +6D0h | 1.32 | 1.584 |
| PRO_TIRES.DynamicGripScale | +70Ch | 1.9 | 2.28 |
| PRO_TIRES.SteeringResponse | +710h | 1.34 | 1.608 |
| TOP_TIRES.DynamicGripScale | +74Ch | 1.95 | 2.34 |
| TOP_TIRES.SteeringResponse | +750h | 1.36 | 1.632 |

Значения в таблице округлены для чтения; manifest хранит точные float32. Каждый коэффициент сцепления/отклика и рейтинг умножен на1.2. Одинаковый коэффициент для всех четырёх уровней шин сохраняет улучшения Street/Pro/Top поверх новой базовой управляемости: установка улучшенных шин не должна возвращать старое, худшее базовое значение. Изменение рейтинга отдельно согласует базовый показатель с запросом; оно не подменяет правку фактических параметров шин.

Другие параметры шин (StaticGripScale, YawSpeedScale, SteeringAmplifier, дрифт), подвески, колеи, диаметра, массы, мощности и максимальной скорости сохранены. Математические +20% относятся к выбранным параметрам; время круга и предел скорости в повороте не объявляются выросшими ровно на20%.

## Как проверены поля

Nikki прочитала исходную базу. Сериализация Tires.Write в Nikki.Support.Underground1.Parts.InfoParts.Tires подтверждает DynamicGripScale +0Ch и SteeringResponse +10h в64-байтовой таблице. Полные сериализованные таблицы Base/Street/Pro/Top найдены ровно один раз внутри текущей записи Mustang по смещениям1E0/6C0/700/740. InitialHandlingRating — Single, положение +270h подтверждено CarTypeInfo.Assemble и исходным значением2. Порядок четырёх колёс подтверждён ранее.

Build-MustangRideHandling.mjs читает только зафиксированную базу F23AAEE7…, проверяет хэш и модель, меняет только13 float. Всего отличились43 байта; все байты остальных машин, остальных блоков GlobalB и других полей Mustang совпадают с рабочей основой.

Новый артефакт artifacts/Mustang/GlobalB.ride-handling.lzc:
B76D009F9C721EC6ED5CF80018B2C3C45947AA76B4E04D8AB6BF11F2C61CDE21.

Карта: MUSTANG.ride-handling.json. Независимое чтение Nikki: MUSTANG.ride-handling.nikki.json. Источник дампера: Dump-MustangRideHandling.cs (класс TuneFields; компилируется локальным x86 csc3.1.426 со ссылками на SDK ref/netcoreapp3.1 и Nikki/CoreExtensions; вызывается dotnet-x86/dotnet.exe <дампер.dll> <GlobalB.lzc>).

## Проверки

Validate-MustangRideHandling.mjs: RIDE_HANDLING_CHECK_OK floats=13 changedBytes=43 rideAdditionalCm=4 gripFactor=1.2 responseFactor=1.2 rating=2.4 upgradeOrderPreserved=1 otherCarsByteIdentical=1.

Независимый загрузчик Nikki перечитал кандидат:45 машин, MUSTANG key07560F1E, передние центры .06632, задние .061059996, рейтинг2.4, все8 параметров шин совпали с ожидаемым множителем1.2.

Install-MustangRideHandling.ps1 Check: pending=1. Он проверяет точный exe и рабочие геометрию, текстуры, ASI, хэши старой/новой базы, закрытие Speed.exe. Устанавливает только Global/GlobalB.lzc через File.Replace с временным stage/rescue и восстановлением при ошибке проверки. Rollback возвращает рабочую F23AAEE7…; постоянные резервные папки не создаются.

Не заменяются: GEOMETRY.BIN A1A6EB6F70FED8546267244970D972221A13501E24B3314CD95CBBECD630AD10; TEXTURES.BIN321BDE2C9FCF80D839E85D3209858F2139FB42331BEDE4DF93E753726C04C29D; AddonPresentationFix.asi4D9B512813C67E3BA403EB22BE31DB3486D609E4F3869814F78FCC1E124DCC48. Исправление пересечений текстур сохраняется. Сохранения не изменяются.

## Состояние

Кандидат собран и статически проверен. Поведение новой посадки и новых параметров в гонке ещё не проверено.

## Установлено

Коммит21cfe86. После пользовательского подтверждения закрытия игры Install-MustangRideHandling.ps1 -Mode Install выполнен через разрешённый exec_command require_escalated. Результат INSTALL_OK rideAdditionalCm=4 handlingFactor=1.2. Повторное чтение установленного GlobalB подтвердило B76D009F9C721EC6ED5CF80018B2C3C45947AA76B4E04D8AB6BF11F2C61CDE21; текстуры321BDE2C… и геометрияA1A6EB6F… сохранились. Поведение в игре после этой установки ещё не проверено.


## Superseded by native rating-data correction

The ride and +20% tire changes in this report remain the rollback baseline, not the final handling-rating candidate. The follow-up changed only eight Mustang tire fields to align the base FE handling gauge with acceleration; the complete field map and checks are in MUSTANG_HANDLING_EQUAL_2026-12-03.md. The temporary MustangBaseRating.asi hook is retired and must not be installed.
