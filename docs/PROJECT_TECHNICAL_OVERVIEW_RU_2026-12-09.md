# Stronghold HD → Xbox 360 Freeboot — полная техническая архитектура проекта

**Дата фиксации:** 09.12.2026  
**Репозиторий:** `l3xtownbeats/STRONGHOLD-XBOX360`  
**Основная ветка:** `main`  
**Целевая платформа:** Xbox 360 Xenon + Xenos, Freeboot/RGH/JTAG, запуск через Aurora  
**Статус документа:** описание реальной архитектуры исходников, реализованных модулей, выбранного метода портирования, границ интеграции и критериев готовности.

> **Главный принцип проекта:** переносится полная Stronghold HD, а не демо, не урезанный рендерер и не отдельная диагностическая XEX. Сохраняются оригинальные ресурсы, кампания, экономика, строительство, юниты, ИИ, звук, интерфейс и сохранения. Уже работающие части не ломаем; недостающие функции реализуем с минимальными контролируемыми изменениями и регрессионными тестами.

---

## 1. Что именно мы создаём

Мы создаём полноценный порт Stronghold HD для Xbox 360 Freeboot/RGH/JTAG. Цель — запускать оригинальную игру на Xenon/Xenos с комфортным управлением Xbox 360 Controller, сохраняя исходные игровые данные и поведение симуляции.

Это не просто «запустить Windows EXE на консоли». Исходная игра — Win32/PE32-программа для x86 Windows. Xbox 360 использует PowerPC Xenon, собственную графическую систему Xenos, XAM/XInput и другую модель ОС. Поэтому необходимы одновременно:

1. загрузка и разбор оригинального PE32;
2. исполнение/перекомпиляция оригинального x86-кода в код для Xenon PPC;
3. реализация Win32/CRT API, которых ожидает оригинальная игра;
4. трансляция графики DirectDraw/оконного вывода в Xenos;
5. адаптация ввода Win32 mouse/keyboard к Xbox 360 Controller;
6. сохранение исходной игровой логики и данных;
7. проверка ABI, исключений, потоков, памяти, файлов, звука, видео и сохранений.

**Приёмочный результат:** полная оригинальная игра проходит старт, меню, кампанию, строительство, экономику, управление армией, сохранение/загрузку и длительную игровую сессию на физической Xbox 360 Freeboot. До такого испытания проект не объявляется готовым.

---

## 2. Целевая система Xbox 360

| Компонент | Целевая характеристика | Что это означает для порта |
|---|---|---|
| CPU | IBM Xenon, 3 ядра PowerPC, 3,2 ГГц | Нужен PPC-код, аккуратная работа с ABI, потоками и кэшами; x86-код напрямую не исполняется |
| GPU | ATI/AMD Xenos, unified shader architecture | DirectDraw/GDI-ориентированный вывод должен быть преобразован в Xenos draw/texture pipeline |
| eDRAM | 10 MiB embedded framebuffer memory | Нужен контроль render targets, resolve, пропускной способности и размеров буферов |
| RAM | 512 MiB unified GDDR3 | Все ресурсы, guest memory, текстуры, декодеры и буферы делят ограниченный бюджет |
| Экранный тракт | Xenos framebuffer + аппаратный display scaler | Текущая проектная цель — внутренний рендер 1280×720 с аппаратным масштабированием под настройку видеовыхода |
| Контроллер | XAM/XInput, аналоговые стики, триггеры, кнопки | Ввод считывается из XAM; виртуальный курсор и камера управляются раздельно |
| Накопители | HDD/USB, файловые устройства Xbox | Игровые данные читаются из GameData; пользовательские сохранения — в разрешённое постоянное хранилище |
| Среда запуска | Freeboot/RGH/JTAG, Aurora | XEX2 запускается как homebrew title; системный NAND не является хранилищем игры |

### Аппаратные ограничения и инженерные правила

- Не рассчитывать на desktop Win32, DirectX для Windows или обычный PC-драйвер.
- Не использовать динамическое выделение больших объёмов без лимитов и учёта фрагментации.
- Для критических структур и декодеров проверять границы, переполнения, выравнивание и размер входа.
- Снижать лишние копирования: по возможности читать ресурсы в ограниченные буферы и загружать текстуры контролируемыми порциями.
- Разделять CPU-подготовку данных и GPU-подачу.
- Не объявлять 1080p native rendering: текущая схема — 720p internal render с hardware scaling, а не доказанный нативный 1080p framebuffer.
- Не использовать NAND/flash, XeKeys, KV и системные firmware-пути. Игровая запись ограничивается разрешёнными пользовательскими устройствами.

---

## 3. Выбранный метод портирования: гибридный native XEX + recompilation оригинального PE32

Мы используем современную гибридную стратегию, сочетающую нативную Xbox 360 оболочку, статическую перекомпиляцию оригинального x86-кода и слой совместимости Win32/CRT. Это более перспективный путь для сохранения оригинальной игры, чем переписывание всей Stronghold с нуля или попытка запустить Windows EXE напрямую.

### 3.1. Основной метод — PCRecomp / статическая перекомпиляция x86 → C → Xenon PPC

Исходный PE32 Stronghold анализируется и преобразуется инструментарием PCRecomp в C-представление функций. Затем код компилируется pinned XSDK toolchain в PowerPC-код Xbox 360.

Смысл метода:

1. **PE32 analysis:** определить заголовки, секции, entry point, импорты, релокации, адресное пространство и функции.
2. **Function discovery:** построить граф вызовов, выявить прямые и косвенные вызовы, таблицы переходов, callbacks и обработчики исключений.
3. **Lifting:** преобразовать машинные инструкции x86 в C-функции с явным состоянием гостевого CPU/памяти.
4. **Guest ABI:** сохранить ожидаемую оригинальным кодом семантику регистров, стека, адресов, возврата, флагов и исключений.
5. **PPC compilation:** скомпилировать полученное C для Xenon через `powerpc-xsdk-elf-gcc`.
6. **Dispatch:** связать guest virtual addresses с сгенерированными функциями и обеспечить безопасный вызов.
7. **HLE:** реализовать импортируемые Windows/CRT функции на стороне Xbox 360, не подменяя игровую логику.
8. **Runtime validation:** проверять поведение на точном исходном PE, а не только факт успешной компиляции.

**Важно:** прямой вызов функций — лишь часть графа исполнения. Косвенные вызовы, IAT function pointers, vtables, callbacks, jump tables и динамически разрешаемые импорты должны быть найдены и разрешены. До этого нельзя считать closure полной.

### 3.2. Native Xbox 360 runtime

Нативная часть собирается в XEX2 с XSDK. Она отвечает за:

- старт и жизненный цикл XEX;
- XAM input и системные диалоги;
- файловую систему и GameData;
- память и ограниченные буферы;
- Xenos display/presentation;
- чтение и декодирование оригинальных ресурсов;
- камеру, виртуальный курсор и контроллер;
- диагностику, профилирование и журналирование;
- запуск гостевого PE runtime после прохождения необходимых gates.

Стандартная XEX сейчас является диагностической/инкрементальной оболочкой для проверки ресурсов, рендеринга и платформенных подсистем. Наличие XEX2 и успешной компиляции не означает, что полная оригинальная игра уже исполняется.

### 3.3. Win32 / CRT HLE compatibility layer

Оригинальный код ожидает Windows API. Вместо запуска Windows мы реализуем необходимые функции в HLE (High-Level Emulation) слое:

- Kernel32-подобные функции и импорты;
- USER32: окна, сообщения, мышь, клавиатура и события;
- CRT: память, строки, обработка ошибок, runtime state;
- TLS/FLS и thread-local данные;
- SEH/EH3: поиск обработчика, unwind, establisher frame и ABI;
- файлы, время, синхронизация и критические секции;
- DirectDraw-совместимый слой для поверхности и презентации.

HLE должен соответствовать поведению, которое реально использует конкретный Stronghold PE. Одного совпадения имени API недостаточно: проверяются calling convention, аргументы, возвращаемые значения, ошибки, состояние потоков и побочные эффекты.

### 3.4. Графический путь: DirectDraw → guest surface → Xenos

Оригинальная игра рассчитана на Windows-графический тракт. Целевой путь:

1. принять гостевые операции и данные поверхности;
2. корректно хранить/обновлять guest framebuffer и палитры/форматы, которые реально использует PE;
3. преобразовать их в поддерживаемые Xbox форматы и текстуры;
4. сформировать геометрию/вершины и команды отрисовки;
5. передать текстуры и draw calls в Xenos;
6. синхронизировать render target, resolve и вывод кадра;
7. измерять CPU/GPU время, пропуски кадров, память и bandwidth.

Текущие нативные Xenos draw, MAP/GM1/TGX декодеры и SHBE atlas pipeline — важные базовые компоненты. Они не доказывают, что все оригинальные игровые экраны и DirectDraw операции уже совместимы.

### 3.5. Почему не переписываем всю игру

Полный rewrite означал бы заново реализовать десятки лет поведения оригинальной симуляции: кампанию, миссии, экономику, работников, производство, здания, стены, осады, армии, pathfinding, AI, интерфейс, скрипты и сохранения. Это резко повышает риск несовпадения с оригиналом.

Наша стратегия — сохранять оригинальную игровую логику там, где её можно корректно перекомпилировать и обслужить HLE, а нативно заменять только платформенные границы: ввод, вывод, файловый слой и Xbox-specific services. Отдельные нативные подсистемы допустимы только там, где они имеют чёткий контракт и не создают вторую, несовместимую игровую симуляцию.

---

## 4. Исходный код: структура и назначение

Основная реализация находится в `xbox360/`, общие декодеры/логика ресурсов — в `game/`, инструменты анализа и проверки — в `tools/`, CI — в `.github/workflows/`.

### 4.1. PE32 loader и гостевая память

| Файл/модуль | Назначение |
|---|---|
| `pe32_image.c`, `pe32_image.h` | Разбор PE32 image и его секций |
| `pe32_loader.c`, `pe32_loader.h` | Загрузка гостевого образа в guest address space |
| `pe32_bootstrap.c` | Подготовка оригинального PE к гостевому исполнению |
| `guest_address_space.c` | Модель гостевого адресного пространства |
| `guest_memory.c` | Ограниченное чтение/запись гостевой памяти |
| `guest_heap.c` | Гостевая куча и выделение памяти |
| `guest_module_registry.c` | Реестр гостевых модулей и адресов |
| `recomp_cpu.c` | Состояние x86 CPU, регистры и guest execution context |
| `recomp_call.c` | Вызов гостевых функций и ABI переходы |
| `recomp_dispatch.c` | Диспетчеризация guest VA в lifted functions |
| `stronghold_hd_full_closure_registry.*` | Реестр функций экспериментального полного direct-call closure, когда он предоставлен CI |

### 4.2. Win32 / CRT HLE и исключения

| Файл/модуль | Назначение |
|---|---|
| `win32_imports.c` | Каталог/разрешение импортов |
| `win32_hle.c` | Реализации Win32/CRT HLE, pointer transforms, TLS/FLS и связанные сервисы |
| `win32_hle_registry.c` | Реестр экспортируемых HLE API |
| `win32_hle_runtime.c` | Runtime-состояние и диспетчеризация HLE |
| `user32_hle.c` | USER32-поведение: сообщения, мышь, клавиатура и окно |
| `ddraw_hle.c` | DirectDraw-совместимые поверхности и presentation hooks |
| `win32_seh.c` | Структуры и базовая логика SEH |
| `win32_seh_dispatch.c` | Обход registration chain, вызов guest handler, проверка unwind/ABI |
| `clock_hle.c` | Время и системные clock services |

SEH/EH3, TLS/FLS и stack unwinding относятся к критическим runtime gates. Нельзя исправлять их по догадке: нужны точные байты/дизассемблирование исходного PE, layout структуры, адреса чтения/записи и regression tests.

### 4.3. Контроллер Xbox 360 — реальные модули

| Файл | Роль |
|---|---|
| `gamepad_state.c/.h` | Нормализация XAM sample, стики, deadzone, cursor/camera deltas, button edges и буфер коротких нажатий |
| `pad_commands.c/.h` | Контекстная машина команд: idle/build/squad/template/menu/pause/settings, действия, модификаторы, zoom gestures |
| `gamepad_win32_adapter.c/.h` | Преобразование физических действий в guest Win32 mouse/key/cursor/wheel state |
| `camera.c/.h` | Камера, центрирование и масштабирование |
| `rts_input.c/.h` | Отдельная legacy RTS input abstraction; не считать главным production input path без проверки callsites |
| `native_gameplay_bridge.c/.h` | Контракт доставки controller intents в callbacks игрового host; не изобретает оригинальные engine entry points |
| `pad_commands.c` | Единственный владелец текущей контекстной интерпретации LT/zoom и command state |

#### Реальная текущая схема стиков

- **Левый стик — виртуальный курсор / focus.** Deadzone около 8%, линейная реакция.
- **Правый стик — перемещение камеры.** Deadzone около 12%, сглаженная cubic response curve.
- **Вверх по стику** соответствует уменьшению экранной координаты Y.
- Камера двигается независимо от курсора.
- LB даёт текущий camera speed boost 1.3×, кроме Squad context.
- LT зарезервирован для zoom gestures; не использовать его как precision placement modifier без согласования конфликтов.
- При fine zoom правый Y временно исключается из camera movement, чтобы одно движение не управляло одновременно зумом и камерой.
- D-pad преобразуется в дискретные направления; правый стик не должен просачиваться в гостевые arrow keys и создавать двойное движение камеры.
- XAM Guide/system UI имеет приоритет: когда системный диалог открыт, его кадры не направляются в RTS-команды.

#### Текущие реальные функции контроллера

Из `gamepad_state.h`:

- `stronghold_gamepad_update(...)` — основной расчёт состояния контроллера.
- `stronghold_gamepad_update_masked(...)` — тот же расчёт с подавлением Right Stick Y, если ось занята fine zoom.
- `stronghold_gamepad_take_pressed(...)` — получение и потребление буферизованного события кнопки.

Из `pad_commands.h`:

- `stronghold_pad_commands_init(...)` — инициализация контекстной машины.
- `stronghold_pad_commands_update(...)` — обработка одного simulation/input frame и выдача action flags.
- `stronghold_pad_commands_will_consume_right_y(...)` — предварительное определение конфликта camera/zoom.
- `stronghold_pad_commands_build_result(...)` — выход из template только после подтверждения commit результата строительства.

Из `gamepad_win32_adapter.h`:

- `stronghold_gamepad_win32_apply(...)` — доставка controller state в гостевой Win32 input.
- `stronghold_gamepad_win32_release(...)` — освобождение/сброс виртуального состояния ввода.

Из `camera.h`:

- `stronghold_camera_step(...)` — шаг камеры.
- `stronghold_camera_center(...)` — центрирование.
- `stronghold_camera_zoom_step(...)` — шаг зума.
- `stronghold_camera_zoom_reset(...)` — сброс зума.

#### Текущая карта кнопок и контекстов

Текущая реализация `pad_commands.c` — это уже существующая внутренняя command state machine, но не окончательно утверждённая карта всех игровых действий. Реальное назначение игровых команд должно быть привязано к оригинальным Stronghold actions и проверено в игре.

| Ввод | Текущая роль в коде/архитектуре |
|---|---|
| Left stick | Виртуальный курсор |
| Right stick | Камера |
| A | В action vocabulary предусмотрено подтверждение; Win32 adapter также использует A как левую кнопку мыши |
| B | Отмена; чистое двойное B — reset жест |
| X | Зарегистрированная кнопка; конкретная игровая команда требует привязки к оригинальному action |
| Y | Переключение Build/Squad контекста в текущей state machine |
| Start | Открыть/подтвердить settings в зависимости от контекста |
| Back | Pause/resume, back или home по контексту |
| LB | Ускорение камеры 1.3× вне Squad/Menu/Pause/Settings |
| RB | Контекстная кнопка; конкретная команда определяется state machine |
| LT | Tap/hold gestures; zoom preset/fine zoom; конфликтует с предложением использовать LT как precision modifier |
| RT | Есть в нормализованном наборе кнопок; не считать radial menu подключённым без подтверждённого action mapping |
| D-pad | Дискретная навигация; в Build-контексте четыре направления выбирают категории Defense/Food/Military/Support; в меню — навигация |
| Guide | Принадлежит системному UI Xbox; не перехватывается RTS |
| LS/RS click | Присутствуют в битовой модели; отдельное игровое действие требует явного mapping |

В коде объявлены контексты `IDLE`, `BUILD`, `SQUAD`, `TEMPLATE`, `MENU`, `PAUSE`, `SETTINGS`; категории строительства `DEFENSE`, `FOOD`, `MILITARY`, `SUPPORT`; шаблоны `TOWER`, `FARM`, `BARRACKS`, `WORKSHOP`. Наличие enum/state machine не означает, что каждый шаблон уже связан с оригинальным зданием и реальной игровой транзакцией.

### 4.4. Выделение войск, группы и приказы

В репозитории уже есть нативные структуры и алгоритмы для прототипирования RTS selection/order layer:

- `unit_selection.c/.h`:
  - `stronghold_unit_selection_rectangle(...)` — выбор юнитов в прямоугольнике по roster и владельцу;
  - `stronghold_unit_selection_type(...)` — выбор типа по focused unit;
  - `stronghold_unit_selection_assign_group(...)` — запись текущего выделения в группу;
  - `stronghold_unit_selection_select_group(...)` — восстановление группы с проверкой roster/owner;
  - `stronghold_unit_selection_clear(...)` — очистка;
  - `stronghold_unit_selection_contains(...)` — проверка присутствия юнита.
- `control_groups.c/.h`:
  - `stronghold_control_groups_init(...)`;
  - `stronghold_control_groups_assign(...)`;
  - `stronghold_control_groups_get(...)`;
  - `stronghold_control_groups_clear(...)`.
- `rts_simulation.c/.h`:
  - `stronghold_rts_world_from_focus(...)` — преобразование focus в world/tile point через переданный input state;
  - `stronghold_rts_unit_order_queue_init(...)` и `..._pop(...)` — очередь приказов;
  - `stronghold_rts_simulation_select_blueprint(...)`;
  - `stronghold_rts_simulation_place_template(...)`;
  - `stronghold_rts_simulation_issue_group_order(...)`;
  - `stronghold_rts_simulation_dispatch_input(...)`.

**Ключевая граница:** эти структуры и функции являются нативной RTS подсистемой/моделью. Пока не доказано, что они управляют оригинальным Stronghold PE и его настоящими unit handles, pathfinding и order routines. Не подменять ими оригинальную симуляцию и не заявлять готовое управление армией, пока bridge не подключён к реальным игровым функциям.

Предлагаемая UX-модель для завершённого порта: курсорный выбор одного юнита, drag/paint selection, добавление/снятие выбора, быстрые группы, выбор типа, команды move/attack/hold/patrol и контекстное radial menu. Комбинации LT/RT и D-pad для «всей армии» пока являются проектными вариантами, а не утверждённой картой кнопок. Сначала исследуются оригинальные функции selection/order и native keyboard shortcuts, затем фиксируется окончательная схема без конфликтов.

### 4.5. Строительство и экономика

Нативные строительные/экономические модули в `CMakeLists.txt`:

- `rts_build_preview.c/.h` — состояние предварительного просмотра и валидации размещения;
- `economy_inventory.c/.h` — inventory/resources;
- `build_order_queue.c/.h` — очередь строительных заказов;
- `rts_simulation.c/.h` — транзакционная координация blueprint/build/order;
- `map_gm1_placement.c` и MAP/world модули — геометрия/размещение визуальных объектов;
- `native_gameplay_bridge.c/.h` — callbacks к host.

Функции preview:

- `stronghold_build_preview_init(...)`;
- `stronghold_build_preview_update(...)`;
- `stronghold_build_preview_format_log(...)`.

Preview принимает от host результат проверки карты. Он не должен сам угадывать terrain, slope, occupancy, costs, mission prerequisites или оригинальные engine calls. Подтверждение не должно автоматически строить здание: commit выполняется только через authoritative gameplay transaction.

Требования к готовой системе:

- preview не меняет ресурсы;
- красный/зелёный/жёлтый индикатор отражает реальный результат проверки;
- цена и footprint показываются до commit;
- A tap создаёт ровно одну команду;
- удержание A не создаёт повторных зданий;
- B отменяет preview без списания ресурсов;
- стены/drag placement проверяются атомарно;
- камера не сдвигает зафиксированную стартовую точку стены;
- экономика, рабочие, производство, доступность зданий и миссионные условия остаются под контролем оригинальной игры.

### 4.6. Ресурсы, мир и рендеринг

В коде присутствуют production decoders и native rendering modules:

- `map_decode.c`, `map_directory.c`, `map_tiles.c`, `map_world.c`;
- `map_graph_builder.c`, `map_projection.c`, `map_render.c`, `map_mesh.c`, `map_preview_mesh.c`;
- `map_gpu.c`, `terrain_gpu.c`, `terrain_mesh.c`, `terrain_xenos.c`, `xenos_draw.c`;
- `gm1_decode.c`, `tgx_decode.c`, `shbe_decode.c`;
- `map_gm1_catalog.c`, `map_gm1_binding.c`, `map_gm1_placement.c`, `map_gm1_scene.c`;
- `baked_atlas_pages.c`, `display_fit.c`, `frame_profile.c`, `resource_budget.c`.

Проверка исходного HD архива зафиксировала 2,913 файлов / 815,099,160 байт, 104 MAP, 180 GM1 и 527 TGX; MAP, GM1 и TGX прошли соответствующие текущие corpus/decoder audits. Это подтверждает разбор ресурсов в пределах аудита, но не завершённый игровой мир, корректную семантику всех объектов или полную кампанию.

### 4.7. Локализация, звук, видео, сохранения

- Русский текстовый runtime использует `locale_runtime.c`, `mission_text_runtime.c`, `campaign_text.c`, `main_menu_text.c`, `dialog_text.c`, `text_encoding.c`.
- Аудит `sh.tex`: 2,874 записей в 249 секциях; 2,759 содержат кириллицу; CP1251 конвертируется в UTF-8/UTF-16 runtime representation.
- `stronghold.mlb` — отдельный mission/localized record container; он не является источником основного русского текста.
- WAV/BIK/RAW/WebM инвентаризированы частично; аудио/видео playback и codec path на Xbox ещё требуют интеграции и runtime проверки.
- Полный save/load, формат совместимых сохранений, атомарность записи и восстановление после отключения питания остаются отдельным acceptance gate.

---

## 5. Как реально работает текущий controller pipeline в main.c

В активном основном цикле `xbox360/main.c` зафиксирована следующая последовательность:

1. проверить, не открыт ли системный Xbox UI;
2. считать один XAM sample через `XamInputGetState`;
3. преобразовать raw sticks, triggers и buttons в `StrongholdGamepadSample`;
4. увеличить input frame counter;
5. спросить `stronghold_pad_commands_will_consume_right_y(...)`, не занят ли Right Stick Y fine zoom;
6. вычислить camera bounds на основе текущего изображения/viewport/zoom;
7. вызвать `stronghold_gamepad_update_masked(...)` для курсора, камеры, deadzone и button edges;
8. вызвать `stronghold_pad_commands_update(...)` для контекстных action flags;
9. если experimental full-closure guest runtime готов и не faulted/exited, вызвать `stronghold_gamepad_win32_apply(...)` для доставки мыши/клавиш в guest;
10. обновить camera state и применить zoom/reset actions;
11. записать диагностический лог.

Важная строка текущего состояния: лог указывает `RTS_HOST=NOT_ATTACHED`. Это означает, что controller sampling/state machine уже подключены к main loop, но authoritative original gameplay host/selection/build/order callbacks ещё не считаются подключёнными. Не путать input plumbing с готовой игрой.

---

## 6. Сборка и инструментальная цепочка

Production build использует:

- CMake ≥ 3.25;
- Ninja;
- pinned XSDK toolchain;
- `powerpc-xsdk-elf-gcc`;
- XEX2 packaging/link tools;
- C17 с `-Wall -Wextra -Werror`;
- host regression tests;
- GCC static analysis;
- source/payload policy gates;
- XEX2 inspection.

Типовой вызов из корня проекта:

```sh
cmake -S xbox360 -B build-xbox360 -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk-c-only.cmake" \
  -DXSDK_TOOLCHAIN="$XSDK_PREFIX" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build-xbox360 --parallel "$(nproc)"
```

Host regression runner: `tools/tests/run_hle_host_tests.sh`.

Экспериментальные опции startup slice/full closure включаются отдельно. Они не должны случайно попасть в production target. `STRONGHOLD_ENABLE_EXPERIMENTAL_FULL_CLOSURE` требует точный сгенерированный closure source; наличие опции не означает, что guest execution уже безопасен.

---

## 7. CI и качество: что считаем доказательством

Проверки разделяются по уровням:

| Уровень | Что доказывает | Чего не доказывает |
|---|---|---|
| Host unit/regression tests | Логика отдельных C модулей и регрессии | Запуск на Xenon |
| Static analysis / warnings-as-errors | Часть ошибок памяти/типов/ветвлений | Правильность поведения оригинальной игры |
| Source/archive/resource audits | Целостность и декодирование исходных данных | Полную игровую семантику |
| XSDK PPC compile | Код компилируется для Xenon | Что XEX успешно стартует |
| XEX2 inspection | Формат, title metadata, sections/imports | Что guest PE работает |
| PCRecomp lift coverage | Охват функций и отсутствие TODO в выбранном closure | Корректность переводимого поведения |
| Xenia | Совместимость с эмулятором при конкретном прогоне | Физическую совместимость Freeboot |
| Физическая Xbox 360 | Реальное поведение на целевой консоли | Длительную стабильность без soak test |

### Известный объём PCRecomp анализа

В ранее прошедшем closure workflow зафиксированы 1,559 reachable function entries, 5,170 direct-call references, 1,446 unique direct targets и 627 indirect-call sites. Для этого среза было заявлено 1,559 zero-TODO lifted functions, 0 TODO и 0 translation exceptions; Xenon PPC compile и изолированный XEX2 link прошли. Сам отчёт помечен `LIFT_COVERAGE_ONLY_NOT_DIFFERENTIAL_NOT_PRODUCTION_LINKED`.

Это сильный compile/lift milestone, но не runtime pass. 627 indirect-call sites и остальные ABI/runtime boundaries остаются критической работой.

### Последние известные workflow runs на момент записи

На commit `06dbbda1a07f53f54a96fe112330fa6f95c17d15` GitHub Actions показывали:

- Direct-call closure lift coverage run **262**, ID `48177437874` — pending;
- Fast Track run **5455**, ID `48177437711` — pending;
- Mission 1 run **467**, ID `48177437875` — pending.

Статусы необходимо перепроверять по GitHub Actions перед любым утверждением PASS. Это снимок на момент аудита, не окончательный результат.

---

## 8. Что уже существует и что ещё не завершено

### Уже присутствует в исходниках / проверках

- Xbox 360 native XEX2 build system и XSDK toolchain integration.
- PE32 image/load/bootstrap infrastructure.
- Guest address space, memory, heap, CPU state and dispatch.
- PCRecomp direct-call closure pipeline и Xenon compile/link workflow.
- Win32/CRT HLE modules, USER32/DirectDraw hooks.
- SEH/EH3 dispatcher и regression tests.
- Gamepad V6 pipeline, context command state machine и Win32 input adapter.
- Camera and zoom modules.
- Native selection/control-group/order data structures and RTS simulation prototypes.
- Build preview, economy inventory and build-order queue modules.
- MAP/GM1/TGX decoders, Xenos rendering and SHBE atlas path.
- Russian text parsing/runtime modules.
- Host regression harness, static-analysis and XEX inspection workflows.

### Не считать завершённым до доказательства

- Original Stronghold PE boot and stable guest execution.
- Correct resolution of every indirect call, IAT pointer, vtable and callback.
- Complete Win32/CRT API semantics and all TLS/FLS/SEH/EH3 paths.
- Complete DirectDraw-to-Xenos parity for all original game screens.
- Full original game loop, campaign start, mission progression and scripts.
- Real construction/economy/worker/production behavior connected to original game engine.
- Original unit selection, army commands, pathfinding and combat connected to genuine unit handles.
- Full audio/music/speech and video playback.
- Full Russian text coverage in every screen/resource.
- Save/load compatibility and data persistence.
- Physical Freeboot/RGH/JTAG boot, controller acceptance, performance and long soak.
- Aurora release package with full original GameData and installation/first-boot validation.

---

## 9. Приоритетный план закрытия

1. **P0 — runtime crash / EH3 / SEH:** точная проверка registration record, establisher frame, scope table, handler ABI, stack bounds, unwind и fault diagnostics.
2. **P1 — TLS/FLS:** подтвердить индекс слота 0 как допустимое значение, корректность `TLS_OUT_OF_INDEXES`, потоковую изоляцию и lifetime данных.
3. **P2 — Win32/CRT HLE:** покрыть реальные импорты оригинального PE и проверять ABI/ошибки/побочные эффекты.
4. **P3 — indirect control flow:** IAT, function pointers, vtables, callbacks, jump tables, dynamically resolved imports.
5. **P4 — guest process lifecycle:** оригинальный PE entry, startup, message pump, thread lifecycle, clean exit.
6. **P5 — DirectDraw/Xenos:** surfaces, palettes, blits, locks, clipping, viewport, frame pacing, memory budgets.
7. **P6 — UI/input:** подключить виртуальный курсор, меню, dialogs, build selection и focus к оригинальным game actions.
8. **P7 — армия:** найти и связать реальные original selection/order APIs; проверить selection rectangle, multi-select, groups, attack/move/hold/patrol.
9. **P8 — строительство/экономика:** подключить preview и транзакции к оригинальным building IDs, costs, prerequisites, workers и world validation.
10. **P9 — звук/видео:** декодирование, микширование, синхронизация, BIK/RAW/WebM compatibility.
11. **P10 — save/load:** оригинальная сериализация или доказанный совместимый bridge, атомарная запись и восстановление.
12. **P11 — полный контент:** вся оригинальная GameData, карты, кампании, локализация и зависимости.
13. **P12 — acceptance:** Xenia с визуальной телеметрией, физическая Freeboot, Aurora, performance profiling, stress и длительный soak test.

### Правило изменений

- Сначала изучить реальные файлы и callsites.
- Изменять минимальный набор строк/модулей.
- Не заменять оригинальную механику предположениями.
- Добавлять regression test к каждому исправлению runtime/ABI.
- Собирать и проверять exact commit.
- Фиксировать hashes, run IDs, логи и известные ограничения.
- Не удалять рабочий код/ресурсы ради «успешной сборки».
- Не выдавать план, компиляцию или тест отдельного модуля за полную готовность игры.

---

## 10. Основные документы проекта

- `README.md` — обзор, build/deployment и release boundaries.
- `PORTING_STATUS_XBOX360.md` — текущие статусные записи, CI, открытые gates.
- `docs/XBOX360_BUILD_PLACEMENT_CONTROLLER_DESIGN.md` — детальная спецификация размещения зданий.
- `docs/XBOX360_RTS_CONTROLLER_UI_DESIGN_2026-12-09.md` — исследование controller-first RTS UI.
- `docs/HD_ORIGINAL_ASSET_CORPUS_AUDIT_2026-12-09.md` — проверка оригинального контента.
- `FIRST_BOOT_ACCEPTANCE.md` — критерии первого запуска.
- `M-GOD_MILESTONE.md` — статус формата/пакетирования.
- `tools/tests/run_hle_host_tests.sh` — host regression runner.

**Итоговая формула проекта:** оригинальная Stronghold HD + PCRecomp x86→C + Xenon PPC/XEX2 + Win32/CRT HLE + DirectDraw→Xenos + controller-first Xbox 360 UX + полные оригинальные данные + проверка на реальной Freeboot-консоли.
