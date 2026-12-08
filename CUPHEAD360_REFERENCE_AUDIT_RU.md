# Cuphead360 — технический аудит практического Xbox 360-порта

**Дата аудита:** 2026-12-08  
**Исходный проект:** https://github.com/dougieprishpreed/cuphead360  
**Изученная версия:** GitHub Release `v1.0.1` (2026-11-28); дополнительно проверен исходный `main` до commit `7f5baac9f4e04bbd28d63ab3feedc9f3d5e14980` (2026-12-06).

## 1. Что подтверждено

Cuphead360 — реальный homebrew-порт под Xbox 360, который собирается пользователем на ПК из его собственной установки Cuphead Steam 1.3.4 (build 9318602). Целевой запуск — `default.xex` на Xbox 360 с homebrew-поддержкой; инструкция прямо описывает копирование папки на USB/HDD и старт из homebrew dashboard.

**Важное уточнение по v1.0.1:** GitHub Release не содержит готовый игровой XEX или полный игровой набор. Опубликован `cuphead360convert.zip` размером 85,617,073 байта. Пользователь сам собирает `default.xex`, затем конвертирует ресурсы своей Steam-копии. Релизная инструкция указывает около 36 GB временного места и около 4.5 GB для готовой папки. Утверждение о готовой раздаче `[RUS][ENG]` этим репозиторием не подтверждается: официальный README не заявляет отдельный RU/EN build.

Источники:
- https://github.com/dougieprishpreed/cuphead360
- https://github.com/dougieprishpreed/cuphead360/releases/tag/v1.0.1
- https://github.com/dougieprishpreed/cuphead360/blob/main/docs/BUILDING.md

## 2. Архитектура порта

Это **не запуск оригинального PC EXE на Xenon** и не обычная эмуляция Windows.

1. Игровая логика Cuphead поставляется в управляемых .NET-сборках Unity (`Assembly-CSharp`, firstpass и связанные managed assemblies). Исходный IL игровой логики сохраняется.
2. Собственный `Cuphead360.Patcher` использует Mono.Cecil. Он публичизирует нужные типы/члены Unity/Rewired и переписывает Unity `InternalCall`, runtime-методы и P/Invoke на вызовы `Cuphead360.Engine.Icalls`.
3. `Cuphead360.Engine` — собственная C#-реализация требуемой части Unity runtime: объекты/компоненты/сцены, анимация, физика, UI, текст, аудио и сбор render list. Это большая отдельная работа по воспроизведению engine semantics, а не механическая замена API.
4. Игровой C#-код компилируется NativeAOT-LLVM в WASI `wasm32`, затем `w2c2` преобразует WASM в C. Полученный C вместе с WASM runtime и host glue компилируется GCC toolchain проекта xSDK под PowerPC Xenon и упаковывается в XEX2.
5. XEX читает вынесенные WASM data segments из `GameData/PLAYER.DAT`. Поэтому XEX и PLAYER.DAT должны быть из одной сборки.

Сборка использует xSDK и vulkan4xenon; shader pipeline компилирует GLSL в Xenos microcode. Между managed runtime и консольной платформой проведена явная C ABI-граница: frame/draw list, текстуры, геймпад, аудио, файловый ввод-вывод и логирование.

Проверенные файлы проекта:
- `managed/Cuphead360.Patcher/Program.cs`
- `managed/Cuphead360.Engine/Impl/`
- `managed/Cuphead360.Player/Cuphead360.Player.csproj`
- `tools/build_managed.py`
- `console/xsdk/CMakeLists.txt`
- `console/xsdk/build.sh`
- `console/ch360_host.h`, `console/ch360_imports.c`

## 3. Конвертация игровых данных

Конвертация выполняется отдельно на ПК, не в XEX:

- Unity serialized files и AssetBundles читаются через UnityPy и сохраняются в собственный CHOB tagged-object format. Для MonoBehaviour сохраняются сериализованные поля, декодируемые по реальным managed-типам игры.
- Texture2D извлекаются в CHTX с форматом Unity, размерами, mip count и pixel/block payload. DXT1/DXT5/BC7 сохраняются в сжатом виде, crunched DXT распаковывается до обычных блоков.
- AudioClip извлекаются и кодируются в Ogg Vorbis; консольный player декодирует их через stb_vorbis.
- Большие текстурные наборы оптимизируются офлайн: atlas clustering, масштабирование выбранных sprite pages, упрощение отдельных тяжёлых мешей, пакеты CTEX/AUDIO и read-ahead lists.

Зафиксированные ограничения формата/носителя:
- pack-файлы делятся до 2,000 MiB: комментарий в stage packager объясняет ограничение 32-битного `off_t` в файловом API;
- имя компонента пути на внутреннем HDD ограничено 42 символами; staging останавливается на более длинных именах;
- XEX и PLAYER.DAT должны совпадать по сборке;
- конвертер проверяет место, пишет лог и может продолжить после прерванного прохода.

Это сильный образец разделения: **оригинальные данные → проверенный offline converter → компактные консольные ресурсы → native XEX**.

## 4. Оптимизация по реальному железу

Особенно полезная часть проекта — не просто renderer, а процесс систематической оптимизации:

- host build проигрывает сцены/уровни и собирает frame, logic, draw, audio, texture-load и allocation telemetry;
- на консоли собираются логи времени кадра, GPU passes, загрузок текстур, texture memory, underruns и ожиданий;
- read-ahead lists формируются из реально сыгранных сцен/уровней и порядка первых использований atlas pages;
- загрузка будущей анимации ограничивается ближайшей частью клипа, а не всеми потенциальными состояниями сразу;
- commit 2026-12-06 описывает использование двухчасовой console session и изменение read-ahead: только первые 0.5 секунды будущих анимаций, полная загрузка при фактическом входе в состояние;
- hot/cold code splitting и linker layout применяются для крупного PPC image. В комментарии CMake указано, что .text около 57 MB выходит за прямой диапазон PPC branch ±32 MB, поэтому горячий код размещается в средней части образа; холодные функции могут собираться с `-Os`, горячие — с `-O2`;
- `-fno-branch-count-reg` и другие compiler workarounds введены из-за воспроизведённых на Xbox ошибок оптимизации/кодогенерации. Эти флаги нельзя механически копировать без соответствующего теста.

В последнем read-ahead commit 807 MB прежних чтений в бою с Devil приводятся как исторический console observation. Снижение количества кадров >50 ms в commit описано как результат симуляции по трассам, а не как отдельный live benchmark после изменения.

## 5. Практическая зрелость и ограничения

Проект демонстрирует реальный рабочий игровой путь, но не является доказательством безошибочной совместимости каждой сцены на каждой консоли.

В issue tracker после v1.0.1 остаются сообщения о чрезмерной яркости hit flash, графических/анимационных дефектах, просадках и тяжёлых зависаниях в отдельных босс-файтах, а также о случаях зависания на загрузке. В issue #5 пользователь описал запуск на RGH с USB и проблему HDD; в комментарии он сообщил, что повторная сборка Steam-версии 1.0.1 решила запуск с HDD. Это хороший пример полезной community feedback loop, но не полный hardware acceptance protocol.

- https://github.com/dougieprishpreed/cuphead360/issues/5
- https://github.com/dougieprishpreed/cuphead360/issues/6
- https://github.com/dougieprishpreed/cuphead360/issues/7
- https://github.com/dougieprishpreed/cuphead360/issues/8
- https://github.com/dougieprishpreed/cuphead360/issues/9

Ветка `main` содержит изменения позже даты v1.0.1 release. Поэтому тег v1.0.1 не следует путать с состоянием текущего исходного дерева.

## 6. Что переносим в Stronghold Xbox 360

### Принимаем как инженерные практики

1. **Оставляем xSDK/XEX2 основным путём.** Это уже согласуется с архитектурой Stronghold. Cuphead подтверждает жизнеспособность открытого XSDK-пути для сложных retail-kernel XEX на RGH/JTAG.
2. **Разделяем native game logic, platform/host ABI и renderer.** Сохраняем чёткие границы Win32/HLE ↔ guest runtime ↔ Xenos renderer ↔ XAM input; не смешиваем игровую логику с железом.
3. **Делаем host oracle + console telemetry.** Для каждой игровой сцены нужны одинаково именованные логи на PC/Xenia/консоли: этап загрузки, время кадра, CPU/render build, GPU/present, память, asset misses, input и audio.
4. **Вводим read-ahead из реальных трасс.** Для Stronghold это прежде всего MAP, GM1/TGX/atlas, UI и данные текущей миссии. Нельзя заранее читать весь набор DE/HD ресурсов или все карты.
5. **Используем измеренные memory budgets и pack limits.** Сегментируем большие пакеты ниже ограничений используемого файлового API; проверяем длину каждого пути для FATX до копирования.
6. **Профилируем hot/cold code и размещение PPC.** Применять hot/cold split и linker layout только после измерения размера .text, branch stubs и профиля вызовов на целевой сборке.
7. **Ведём bug/acceptance loop по отдельным сценам.** «Запускается» не равно «проходима кампания»: меню, карта, строительство, юниты, бой, сохранение, звук и длительная стабильность должны иметь раздельные критерии.

### Не переносим напрямую

Cuphead имеет исходную managed Unity/C#-логику. Его связка NativeAOT-LLVM → WASM → w2c2 и Mono.Cecil Unity-Icalls не является способом преобразовать Stronghold.exe: Stronghold — нативный x86 PE32 с Win32/DirectDraw зависимостями. UnityPy/CHOB/CHTX тоже не понимают Stronghold MAP/GM1/TGX. Использовать эти инструменты вместо текущего PCRecomp и проверенных Stronghold resource readers нельзя.

### Решение по текущему Stronghold

**Не переключать проект на XNA, XDK 21256 или libxenon ради Cuphead-подобного результата.** Сохранять текущий xSDK C/C++ XEX2 target и продолжать PCRecomp/HLE путь. Первоочередная задача — добиться устойчивого исполнения оригинального Stronghold PE32 через guest runtime и закрыть первую runtime fault; расширение числа lifted функций до этого не является доказательством playable port. После первого устойчивого входа в игровой цикл внедрять сценовое профилирование/read-ahead и пошаговое подключение DirectDraw/Xenos, audio, input и save/load.

**Итог:** Cuphead360 принят как образец организации реального порта, offline asset pipeline, XEX toolchain, hardware profiling и read-ahead. Его Unity/C#-специфичная реализация не копируется и не считается заменой Stronghold PCRecomp.
