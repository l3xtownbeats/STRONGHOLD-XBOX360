# PORTLOG — Stronghold Xbox 360 MVP

Дата сессии: 2026-12-05
Репозиторий: `l3xtownbeats/STRONGHOLD-XBOX360`
Рабочая ветка: `mvp/step-1-audit-2026-12-05`
Базовый HEAD: `bcfae884bda935dd396b4036183e384fa97b4a33`

## Сессия 1 — STEP 1: hello.xex / аудит окружения — 2026-12-05

- Статус: **PARTIAL / BLOCKED (hardware acceptance)**

### Что проверено

- Локальная среда исполнения: Python 3.13.5, Git 2.47.3, CMake 3.31.6, Ninja 1.12.1, GCC/G++, Clang/Clang++ доступны.
- В текущем контейнере отсутствуют VS2010/MSBuild/Visual Studio, XDK/XSDK checkout и переменные окружения XDK/XSDK, Neighborhood, xbdm, XexTool, Ghidra и Xbox 360. Это аудит только текущей рабочей среды, а не компьютера пользователя.
- В репозитории есть XSDK runtime probe `xbox360/k1_hello_xenos.c`. Он пишет `STRONGHOLD360 K1 HELLO`, состояние логгера и периодические `tick` записи через проектный XSDK logger.
- K1 отключён по умолчанию: в `xbox360/CMakeLists.txt` он включается опцией `STRONGHOLD_BUILD_K1`. В последнем изученном успешном CI запуске нет подтверждения, что этот K1 target был собран.
- Успешный CI run `47133168753` от 2026-12-03, commit `b5a37db430620c442d2ada7858e68e1c38120166`, собрал **стандартный sample из pinned XSDK**: `hello-xenos.xex`, 397,312 bytes, SHA-256 `c8e58a475eefea4a0c6a4eaf16b412aea699d6f4a391196ae6399c637add5e50`. Проверка XEX2/imports прошла (`title_id=0x5853444B`, 2 libraries, 3 sections). Это подтверждает сборку и статическую проверку sample, но не запуск K1 и не вывод строки на физической консоли.
- Тот же CI run собрал диагностический `StrongholdXbox360.xex`: 503,808 bytes, SHA-256 `e84c8d9fdc51e65fd8be85d31303ea6f69d68a8733e59f7c0b83f2aa8c15cadf`; XEX2/import inspection прошла. Этот бинарник — диагностический скелет, не playable skirmish.
- На текущем HEAD `bcfae884bda935dd396b4036183e384fa97b4a33` CI run `47526781983` завершился FAILURE в job `GATE-A BUILD`. Быстрые headless/regression проверки прошли, но полный host-test остановлен `tools/tests/test_public_asset_exclusion.py` до установки/запуска XSDK build. Build и XEX steps были skipped.
- Причина текущего CI failure: публичный индекс Git содержит 44 отслеживаемых RAR-тома с именами `ARHIVE/Stronghold HD VIDEO.part01–21.rar` и `ARHIVE/Stronghold HD.part01–23.rar`. Тест намеренно запрещает tracked proprietary payload extensions. Защиту ассетов не отключать и не ослаблять.
- Имя upstream неоднозначно: найденные репозитории с точным названием `openStronghold` описывают Java implementation, но найден и подходящий C++ кандидат — `sourcehold/Sourcehold` (MIT). Его README называет движок ранней стадией разработки и сообщает, что проект заморожен до прояснения возможностей Stronghold Definitive Edition; проект не обещает 100% точный source port.
- Одноитерационный аудит `sourcehold/Sourcehold`: top-level CMake подключает `src` и `test`; `src/CMakeLists.txt` разбивает код на System, Common, SDL, FFMPEG, Audio, Events, ECS, GUI, Rendering и Parsers. Парсеры включают ANI/CFG/GM1/HLP/MAP/MLB/RIFF/TEX/TGX/VolumeTxt; rendering включает Camera/Display/Font/Renderer/Surface/Texture/TextureAtlas/Tileset/BinkVideo; события в текущем CMake — Keyboard/Mouse/Touch. Зависимости upstream: SDL2, OpenAL, FFmpeg, zlib blast, EnTT, ghc filesystem и cxxopts.
- Ограничение Sourcehold: `World::Play` сейчас выглядит как debug scene со spawn deer/lord/trees и базовым update/render loop; это не готовый skirmish с экономикой, строительством, AI и полноценной системой команд. Xenon target потребует заменить SDL/аудио/видео-зависимости, сделать отдельный D3D9CP/XInput backend и проверить C++ subset/библиотеки на XDK.
- Текущая ветка `l3xtownbeats/STRONGHOLD-XBOX360` пока не импортирует Sourcehold: её игровой runtime преимущественно C17/XSDK C modules. Не декомпилировать оригинальный EXE; переносить только допустимые открытые/собственные модули и помечать пробелы как RECON.
- Текущий проект — преимущественно C17/XSDK-специфичный диагностический runtime и набор изолированных C-модулей. PC host tests запускаются GCC/Clang напрямую; полноценный PC game executable/windowed test scene и игровая симуляция skirmish пока не подтверждены.

### Найденные и исправленные ошибки

- В этой сессии код не менялся. Не делалось обходов test gate, не удалялись source archives, не переписывалась Git history и не выполнялся force-push.
- Зафиксировано важное различие: XSDK sample `hello-xenos.xex` build-pass ≠ K1 logger build-pass ≠ запуск на Xbox 360 с наблюдаемой строкой в xbdm.

### Осталось

- Получить чистый публичный source tree без proprietary RAR/asset payloads, сохранив их в отдельном private asset source с SHA-256 manifest. После перемещения нужно корректно обновить source-lock/CI; нельзя просто отключить asset-exclusion test. Поскольку содержимое уже попадало в публичную Git history, простое удаление из HEAD не гарантирует очистку прежних объектов.
- Включить сборку K1 в обязательный ранний XSDK step, собрать `StrongholdK1.xex`, проверить XEX2/imports и сохранить hash/log.
- Выполнить физический deployment на RGH/JTAG через Neighborhood/xbdm или разрешённый USB smoke-path; подтвердить строку `STRONGHOLD360 K1 HELLO` и tick в логе. Сборку нельзя считать пройденной до этого наблюдения.
- После K1 перейти к критическому MVP пути: K4/render+pad first frame → одна карта/skirmish logic → end-to-end match → RU UI → save/load.

### TODO-VERIF

- Проверить компиляцию `STRONGHOLD_BUILD_K1=ON` на точной pinned XSDK revision и реальные импорты K1 XEX.
- Подтвердить фактический transport/path логгера на физическом FreeBoot/RGH: файл, UDP/DebugMon либо другой документированный канал; отдельно подтвердить захват через xbdm.
- Сверить наличие VS2010 SP1 и XDK 21256.3 на целевой Windows-машине. Они не обнаружены в текущем контейнере.
- Определить C++/Java/C baseline, который реально пригоден для игрового слоя. Текущий найденный OpenStronghold upstream — Java; текущий Xbox runtime — C17.
- Получить оригинальные Stronghold 1/HD игровые данные только из private, legally owned asset source; публичные release artifacts должны оставаться без игровых ассетов.

### BLOCKED

1. **Физическая консоль:** нужна Xbox 360 RGH/JTAG с Aurora и доступным xbdm/Neighborhood или USB smoke channel. В текущей среде консоли нет.
2. **Target toolchain:** нужен доступ к установленным VS2010 SP1 + XDK 21256.3 либо к pinned XSDK runner; локально они не обнаружены. CI использует pinned XSDK, но последний run остановлен до XDK build на asset-exclusion gate.
3. **Private assets:** исходные игровые архивы должны быть перенесены/смонтированы из private asset source; текущая публичная source tree проверка это блокирует.

### Следующий шаг

- P0: устранить источник CI failure миграцией proprietary архивов из публичного source tree в private asset storage и согласованно обновить source manifest/lock, не ослабляя проверку.
- P0: сделать K1 отдельным обязательным первым XSDK target и получить новый CI PASS с `hello/K1` hash + import report.
- P0: физический запуск K1 и запись строки `STRONGHOLD360 K1 HELLO` в xbdm/log evidence.
- После аппаратного PASS — K4 first-frame/controller path; не расширять второстепенные системы до первого playable loop.

