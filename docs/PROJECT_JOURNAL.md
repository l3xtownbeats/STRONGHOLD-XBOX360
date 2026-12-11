# Журнал проекта Stronghold HD → Xbox 360 Freeboot

## Запись 2026-12-09 — Полная фиксация технической архитектуры и критериев

**Репозиторий:** `l3xtownbeats/STRONGHOLD-XBOX360`  
**Основная ветка:** `main`  
**Состояние на входе:** commit `06dbbda1a07f53f54a96fe112330fa6f95c17d15`  
**Цель:** полная оригинальная Stronghold HD на Xbox 360 Freeboot/RGH/JTAG; не демо и не ограниченный диагностический XEX.

### 1. Зафиксированная цель / БАЗА

- Полная оригинальная игра и исходный контент.
- Удобное, точное и интуитивное управление с Xbox 360 Controller.
- Левый стик — виртуальный курсор/focus; правый стик — камера.
- Строительство и развитие поселения, экономика, ресурсы, производство, работники.
- Выбор одиночных юнитов, групп и армии; приказы и контроль.
- UI, камера, zoom, меню, сохранения/загрузка.
- Стабильная работа на Xbox 360 Freeboot.
- Не ломать подтверждённо рабочее; исправлять только найденные дефекты и закрывать отсутствующие функции.
- Не удалять оригинальные ресурсы, не отключать проверки, не подменять полный порт демо.

Это критерии приёмки, а не утверждение, что все функции уже реализованы.

### 2. Метод портирования

Зафиксирована гибридная архитектура:

1. Нативная Xbox 360 XEX2 оболочка на XSDK.
2. Анализ и загрузка исходного Windows PE32.
3. PCRecomp lifting оригинального x86 кода в C.
4. Компиляция lifted C в Xenon PowerPC через pinned XSDK toolchain.
5. Guest memory/CPU/ABI/dispatch для сохранения семантики оригинальных функций.
6. Win32/CRT HLE для необходимых импортов.
7. USER32/DirectDraw compatibility и перевод вывода в Xenos.
8. XAM/XInput → виртуальный курсор/камера/команды → Win32 guest input.
9. Регрессионные тесты, static analysis, PPC build, XEX2 inspection, Xenia и физическая консоль как разные уровни доказательств.

Это современный гибридный путь сохранения оригинального кода; не заявляется как автоматически «лучший в мире». Его преимущество — сохранение оригинальной логики при нативной адаптации платформенных границ.

### 3. Контроллер — подтверждённая реализация в исходниках

Активный участок `xbox360/main.c`:

- считывает XAM через `XamInputGetState`;
- не передаёт кадры в RTS, пока открыт системный Xbox UI;
- нормализует один sample;
- вызывает `stronghold_pad_commands_will_consume_right_y`;
- вызывает `stronghold_gamepad_update_masked`;
- вызывает `stronghold_pad_commands_update`;
- при готовом experimental full-closure guest runtime вызывает `stronghold_gamepad_win32_apply`;
- обновляет камеру и zoom;
- пишет V6 diagnostics.

Основные модули и API:

- `gamepad_state.c/.h`: `stronghold_gamepad_update`, `stronghold_gamepad_update_masked`, `stronghold_gamepad_take_pressed`.
- `pad_commands.c/.h`: `stronghold_pad_commands_init`, `stronghold_pad_commands_update`, `stronghold_pad_commands_will_consume_right_y`, `stronghold_pad_commands_build_result`.
- `gamepad_win32_adapter.c/.h`: `stronghold_gamepad_win32_apply`, `stronghold_gamepad_win32_release`.
- `camera.c/.h`: `stronghold_camera_step`, `stronghold_camera_center`, `stronghold_camera_zoom_step`, `stronghold_camera_zoom_reset`.

Текущие параметры: левый стик — ~8% radial deadzone, linear response; правый — ~12% radial deadzone, cubic response; LB — 1.3× camera boost вне Squad; LT занят zoom gestures; Right Stick Y исключается из pan, когда используется fine zoom. D-pad — дискретный ввод; правый стик не должен синтезировать guest arrow keys.

**Ограничение:** main loop сам логирует `RTS_HOST=NOT_ATTACHED`. Следовательно, controller sampling/state machine подключены, но authoritative original gameplay host callbacks не считаются подключёнными. Это не готовое управление оригинальной игрой.

### 4. Selection / army / build modules

Присутствуют нативные прототипы/модули:

- `unit_selection.c/.h`: rectangle/type selection, assign/select group, clear, contains.
- `control_groups.c/.h`: init/assign/get/clear.
- `rts_simulation.c/.h`: world-from-focus, unit order queue, blueprint select, place template, issue group order, dispatch input.
- `rts_build_preview.c/.h`: preview state, validation result, deterministic log; confirmation не строит объект автоматически.
- `economy_inventory.c/.h`, `build_order_queue.c/.h`: нативная модель ресурсов и очереди.

**Ограничение:** наличие этих API не доказывает связь с настоящими unit handles, оригинальными building IDs, original pathfinding/AI/economy routines. Нельзя объявлять выбор армии/строительство готовыми, пока bridge не связан с оригинальным движком и не подтверждён игровым тестом.

### 5. Основной кодовый стек

- PE32: `pe32_image.c`, `pe32_loader.c`, `pe32_bootstrap.c`.
- Guest runtime: `guest_address_space.c`, `guest_memory.c`, `guest_heap.c`, `recomp_cpu.c`, `recomp_call.c`, `recomp_dispatch.c`, `guest_module_registry.c`.
- HLE: `win32_imports.c`, `win32_hle.c`, `win32_hle_registry.c`, `win32_hle_runtime.c`, `user32_hle.c`, `ddraw_hle.c`, `clock_hle.c`.
- Exceptions: `win32_seh.c`, `win32_seh_dispatch.c`.
- Graphics/assets: MAP/GM1/TGX/SHBE decoders, map/world/mesh/GPU modules, `terrain_xenos.c`, `xenos_draw.c`.
- Localization: `locale_runtime.c`, `mission_text_runtime.c`, `campaign_text.c`, `main_menu_text.c`, `dialog_text.c`.
- Input: V6 gamepad modules above.
- Build: CMake, Ninja, pinned XSDK, `powerpc-xsdk-elf-gcc`, XEX2.

Полная карта исходников и API записана в `docs/PROJECT_TECHNICAL_OVERVIEW_RU_2026-12-09.md`.

### 6. Аппаратная цель

- Xenon CPU: 3-core PowerPC, 3.2 GHz.
- Xenos GPU: unified shader architecture, 10 MiB eDRAM.
- RAM: 512 MiB unified GDDR3.
- Цель рендера — 1280×720 internal с аппаратным scaling; не называть это native 1080p.
- GameData читается с разрешённого диска/USB; NAND/flash не используется.

### 7. Проверенные данные ресурсов

Согласно последней записи `PORTING_STATUS_XBOX360.md` и corpus audit:

- 23-volume HD archive: 2,913 files / 815,099,160 bytes extracted.
- 104/104 MAP прошли текущие production parser и CRC/schema checks.
- 180/180 GM1 и 527/527 TGX прошли текущие full-decode audits.
- Russian `sh.tex`: 2,874 records / 249 sections; 2,759 Cyrillic records.
- 1,933 WAV headers прошли проверку; 95 BIK inspected; 41 RAW music filenames matched to PE; 4 PE-referenced RAW files отсутствуют в данном архиве.
- Отдельный видеокорпус: 174 WebM inspected; Xbox playback/transcode path не закрыт.

Данные выше подтверждают проверки corpus/форматов в пределах указанных gates, не полную игровую интеграцию.

### 8. PCRecomp closure evidence

Последний зафиксированный успешный lift/compile/link milestone в документации:
- 1,559 reachable function entries;
- 5,170 direct-call references;
- 1,446 unique direct targets;
- 627 indirect-call sites;
- 1,559 zero-TODO lifted functions, 0 TODO, 0 translation exceptions;
- EH3 static metadata gate 109 targets;
- Xenon PPC compile и isolated XEX2 link PASS.

Отчёт имеет статус `LIFT_COVERAGE_ONLY_NOT_DIFFERENTIAL_NOT_PRODUCTION_LINKED`. Это не доказательство корректного исполнения игры. Indirect calls, ABI/runtime, DirectDraw, audio/video, game loop и физическая консоль остаются открытыми.

### 9. CI snapshot

На commit `06dbbda1a07f53f54a96fe112330fa6f95c17d15` при последнем запросе GitHub API:
- Closure run 262 / ID `48177437874` — pending;
- Fast Track run 5455 / ID `48177437711` — pending;
- Mission 1 run 467 / ID `48177437875` — pending.

Эти статусы нужно повторно проверить после завершения; пока не маркировать PASS.

### 10. Ближайшие приоритеты

P0 EH3/SEH crash and ABI; P1 TLS/FLS; P2 Win32/CRT API; P3 indirect calls; P4 original PE startup and process lifecycle; P5 DirectDraw/Xenos; P6 original UI/input; P7 real army selection/orders; P8 original build/economy integration; P9 audio/video; P10 save/load; P11 full content; P12 Xenia and physical Freeboot acceptance + stress/soak.

### 11. Граница готовности

**На момент записи:** исходники, нативная оболочка, части HLE, input pipeline, resource decoders и экспериментальная PCRecomp closure infrastructure существуют. Некоторые build/resource/host-test gates уже проходили в отдельных commits/workflows. Полный original-game runtime, полная интеграция gameplay, физический запуск Freeboot и 100% playable release не подтверждены.

Не публиковать XEX/JTAG package как готовый продукт, пока он не прошёл полный runtime/hardware acceptance. Не включать оригинальные copyrighted game payloads в публичный Git.

---

## Правило журнала

Каждая новая запись должна содержать: дату, исходный commit, точные файлы/функции, что изменено, почему, regression tests, CI run IDs и фактические результаты, артефакты/hashes, ограничения и следующий приоритет. Никаких PASS без логов и никакого «игра работает» без подтверждения на целевой среде.


---

## Запись 2026-12-09 — GitHub-витрина, controller research и актуальный CI snapshot

**Репозиторий:** `l3xtownbeats/STRONGHOLD-XBOX360`  
**Основная ветка:** `main`  
**Исходный HEAD перед документальными изменениями:** `c27f643963e5606a6984d5347329d21e6b7e936f`  
**Последние видимые инженерные коммиты перед ним:** `6c3ad762e863cbeedc7b09b37a1d839ae2db2d6f`, `1a290c3e7c55187936552eb22dc7b0a03e5a6853`, `06dbbda1a07f53f54a96fe112330fa6f95c17d15`.  
**Правило сохранности:** исходники, тесты, build-конфигурация и архивы не изменялись. Все изменения этой записи — только README и документация.

### 1. Сверка веток

Сравнение `main` с `research/xbox360-rts-controller-ui` показало:
- `main` опережает research-ветку на 37 commits;
- research-ветка имеет 1 уникальный commit после общего предка `a9d4bc7c0812b4d9420fae480ac7e371fa50d65d`;
- единственный файл из этого уникального commit — `docs/XBOX360_RTS_CONTROLLER_UI_DESIGN_2026-12-09.md` (187 строк, новый документ).

Документ перенесён в `main` как отдельный документальный файл. История веток не переписывалась; merge/force-push не выполнялись. В исследовательском документе сохранены выводы по Halo Wars, C&C 3, BFME II-подобной cursor/camera схеме, радиальным меню, input ownership, selection assist и acceptance gates. Это дизайн-контракт/исследование, не доказательство завершённой реализации.

### 2. Витрина README

В начало README добавлены:
- выразительный заголовок **STRONGHOLD HD → XBOX 360 FREEBOOT**;
- реальный игровой скриншот Stronghold HD (LaunchBox Games Database, gameplay image), с явной атрибуцией и пояснением, что это не скриншот порта на Xbox;
- краткая таблица платформы и аппаратных характеристик Xbox 360;
- описание PC → Xbox 360 porting pipeline: PE32/x86, PCRecomp x86→C, Xenon PPC, XEX2, guest ABI/memory/dispatch, Win32/CRT HLE, USER32/DirectDraw compatibility и XAM/XInput → Xenos;
- таблица актуальной V6 схемы геймпада и точные ограничения текущей интеграции.

### 3. Аппаратный профиль, зафиксированный в README

- IBM Xenon — 3-core PowerPC, 3.2 GHz.
- ATI/AMD Xenos — unified shader GPU, 10 MiB eDRAM.
- 512 MiB unified GDDR3.
- Внутренний render target 1280×720; аппаратное масштабирование вывода до 1080p не означает native 1080p rendering.
- Freeboot/RGH/JTAG, Aurora, XEX2, pinned XSDK и `powerpc-xsdk-elf-gcc`.

### 4. Геймпад и граница готовности

Каноническая базовая схема: левый стик — виртуальный курсор/focus; правый — камера. Документированы A/B/X/Y, D-pad, LT/RT, LB/RB, Start/Back и их контекстное поведение V6. В README отдельно указано, что `RTS_HOST=NOT_ATTACHED`: input sampling/state machine существуют, но authoritative original gameplay callbacks пока не доказаны как подключённые. Нельзя объявлять выбор армии, строительство и приказы полностью готовыми только по наличию host-side модулей.

### 5. GitHub Actions — фактические результаты после commit `c27f643963e5606a6984d5347329d21e6b7e936f`

**Fast Track #5461**, run ID `48177901601` — `completed / success`.
Успешные job:
- SMOKE FIRST — host GM1/MAP fixtures + Aurora packager;
- OWNER-AUTHORIZED SOURCE ARCHIVE LOCK — проверка идентичности 73 RAR-архивов и release exclusion;
- GATE-A BUILD — host tests, GCC static analysis, R101 NAND/flash gate, XSDK toolchain, native XEX2 build;
- экспериментальный четырёхфункциональный startup slice с Xenon XSDK с пометкой **not a release build**.

В этом прогоне реальные private MAP/GM1 проверки, публикация Release, Xenia Canary и release-lock jobs были **skipped**. Следовательно, зелёный Fast Track не означает полного игрового запуска или готовности релиза.

**Mission 1 #473**, run ID `48177901593` — на момент проверки `in_progress`. Job `build` находился на этапе восстановления Xenon toolchain cache; дальнейшие шаги ещё не завершились. PASS не присваивать до финального результата.

### 6. Технический статус без завышения

Полный PC guest runtime, обработка всех indirect calls/IAT/vtables/callbacks, полный Win32/CRT и SEH/EH3/TLS/FLS, DirectDraw→Xenos parity, game loop, campaign, economy, AI, construction, audio/video, save/load и физический Freeboot acceptance остаются незакрытыми или не подтверждены. Последний известный PCRecomp fault — access violation на guest EIP `0x0053F3E0`. Компиляция и lift coverage не являются доказательством корректного исполнения.

### 7. Защита исходников и архивов

В рамках этой работы:
- не открывались для изменения и не переписывались исходники;
- не перемещались/переименовывались/удалялись исходные каталоги;
- не менялись тесты, build scripts, toolchain config и runtime modules;
- не менялись и не пересобирались архивы;
- не выполнялись массовые удаления, force-push или переписывание истории.

Изменения ограничены README и документами проекта. Это ограничение действует до полного рабочего релиза и личного подтверждения владельца.

### 8. Следующие приоритеты

1. Дождаться итогового статуса Mission 1 #473 и зафиксировать его по фактическим logs.
2. Продолжить P0 runtime fault/EH3/SEH разбор на отдельной инженерной ветке, не меняя исходники без отдельного разрешения.
3. Проверить реальные guest gameplay callbacks и input ownership.
4. Закрыть indirect calls, Win32/CRT, DirectDraw/Xenos, campaign/gameplay/audio/save-load.
5. Провести Xenia визуальную проверку и физический Freeboot/RGH/JTAG acceptance.
6. Только после полного acceptance готовить релизный пакет; до личного подтверждения исходники и архивы остаются неприкосновенными.


---

## Запись 2026-12-11 — обязательная привязка FATX file backend к original PE runtime

**Исходная ветка:** `main` @ `ce769f98ab805c36d55ff9ee6db2b8d2552bcadf`  
**Рабочая ветка:** `fix/full-closure-bind-fatx-file-backend`

### Найденный барьер
Экспериментальный PE32 bootstrap создавал `StrongholdWin32HleContext`, но путь `run_experimental_full_closure_pe_boot()` не вызывал `stronghold_platform_bind_win32_hle_file_ops()`. При этом сам callback backend уже реализован в `xbox360/platform_file.c`: NtCreateFile/NtReadFile/NtWriteFile, path existence, directory creation, file enumeration и bounded stream/read logic. Без регистрации callbacks оригинальные Win32 file APIs не могли использовать реальный `game:/GameData` на Xbox 360; наличие файловых функций в HLE само по себе этого не решает.

### Исправление
- После успешного `stronghold_pe32_bootstrap_init()` и до `stronghold_pe32_bootstrap_load()` вызывается `stronghold_platform_bind_win32_hle_file_ops()`.
- При ошибке привязки bootstrap закрывается и запуск прекращается fail-closed.
- При успехе пишется диагностический marker `FULL_CLOSURE_WIN32_FILE_BACKEND=READY`.
- Существующие file/path/find/delay callbacks используются без изменения проверенного `platform_file.c`.

### Регрессия
`tools/tests/test_full_closure_boot_policy.py` теперь проверяет порядок bootstrap → file backend bind → PE load, а также наличие success/failure markers. Это проверяет именно lifecycle wiring; дальнейшее чтение конкретных HD ресурсов из guest runtime всё равно требует Xenia/hardware evidence.

### Граница подтверждения
До CI это изменение не считается прошедшим сборку. Marker о привязке backend подтверждает лишь подключение callbacks, не полный файловый parity, звуковое воспроизведение или играбельность. Требуются последующий Xenia guest run и физическая Freeboot/RGH/JTAG проверка.
