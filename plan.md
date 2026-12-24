# Cruiser: Saltbay — план проекта

[Game title and naming rules](AGENTS.md#game-title)

[Задачи](#задачи) · [Направления](#направления) · [Разработка](#разработка) · [История](#история)

## Задачи

**Обновление правил проекта.** После реализации каждой такой функции, как эффекты погоды,
работа дворников или подъём подвесных моторов, обновить [AGENTS.md](AGENTS.md).
До закрытия задачи описать требования к новым и обновляемым моделям и способы проверки функции в игре.

### В ближайшее время

- [ ] **Дать игроку возможность поднимать и опускать подвесные моторы.**
  Проверить, что при подъёме и опускании моторы не задевают транец и друг друга.
  Когда винт полностью выходит из воды, тяга и струя за винтом должны исчезать.

  [Модели судов и моторов](assets_src/vessels/CREDITS.md) · [Крепления и поворот моторов Angler](src/sections/FleetBoat.h#L188-L205) · [Проверка работы винта](scenarios/water_outboard.txt)

- [ ] **Run the large test of Quench 0.36.0 and of textures by distance.** The release went out without it.
  In Quench run `tools/check.sh full`, which includes the sanitizers, and `tools/check.sh step web`.
  In the game compare whole and fitted maps (`set texture_fit off|on`) at the helm of every boat and aircraft that has
  not been compared yet, in Drive, in Strategy and in the town. Start with the planks of the Pilot's cockpit, which are
  slightly softer. Measure memory and time while the game loads, and run `water_textures`, `water_instruments`,
  `water_dials` and `water_jet_helm`.

  [What has been compared](devlog/2026-12-24.md) · [Rules per texture](src/sections/TextureSizes.h)

- [ ] **Bring the great bay into the main branch.** The high island north of the archipelago lies on the branch `great-bay`
  of this repository, of Saltwind and of Quench. So far it was judged in captures and recorded frames only.
  - [ ] **Play it.** Cruise along the shores and fly over the mountains in a window, by day, in the evening, at night and
    in a storm, by default and at the highest graphics settings.
  - [ ] **Choose a tree distance.** Compare the four steps of **Graphics → Tree distance** from the plane, by their look
    and by the FPS in the menu, and decide on the default.
  - [ ] **Look for the border between models and pictures.** Trees now change one by one. If a border still shows in
    flight, match the brightness of the pictures to the models, against the sun first.
  - [ ] **Merge Quench first.** Run its `tools/check.sh full` and `step web` and look at the water's captures,
    then move the pin of the game.
  - [ ] **Squash before a push.** The branches hold several versions of the same large files in Git LFS: 743 MB here
    instead of 174, 1,431 MB in Saltwind instead of 344.
  - [ ] **Choose what the browser demo gets.** Its build leaves the island out. Run the build and see that the short
    cruise still works without it.
  - [ ] **Finish the plants in Saltwind.** Bay rum, fig and guava berry need sheets with simple leaves. The sea stack
    waits for a place off the headlands.
  - [ ] **Give trees a body.** A boat and a plane pass through them today.
  - [ ] **Free memory of ray tracing.** The pictures of distant trees fill its structures although no ray meets them.
    This needs a flag in Quench.

  [The great bay](README.md#great-bay) · [Nine views](scenarios/isles_bay.txt) · [What was measured and what is open](devlog/2026-12-24.md)

### Boat materials and bump mapping

Before marking any of the four refinements or two new boats below complete, check its
[materials and bump mapping](README.md#marine-materials-and-build-size). Use the
[Saltwind finishes and normal maps](assets_src/materials/CREDITS.md#shared-marine-finishes)
to match the roughness, grain direction and scale of each surface to real-world references.
Inspect the hull, deck, upholstery, controls, sails and rubber where fitted. Check for
stretched textures, visible seams and excessive relief under low-angle light, both
[up close](scenarios/water_materials.txt) and through all four detail levels.

### Boat model refinements

Refine these four boats in Saltwind before the fleet-wide water drop work.
Leave Thunder unchanged. It is a test boat.

- [ ] **Mistral (Sloop 22)** — refine the hull, deck fittings, rigging and cockpit instruments.
  [Sailing controls](README.md#jet-propulsion-and-sailing) · [Rig checks](scenarios/water_rig.txt)
- [ ] **Moana (Tiki 26)** — refine both hulls, the connecting deck, rigging and linked tillers.
  [Twin tillers](README.md#L803-L804) · [Sailing rig](src/sections/SailRig.h)
- [ ] **Pilot** — refine the red hull, wheelhouse and flybridge, including both helm stations.
  [Pilot checks](scenarios/water_pilot_rig.txt) · [Instruments](scenarios/water_instruments.txt)
- [ ] **Bowrider** — refine the open bow, seating, helm and transom around the single Rivaro 200 outboard.
  [Outboard assembly](assets_src/vessels/CREDITS.md#L19-L25) · [Helm checks](scenarios/water_dials.txt)

For each boat, [check real-world references](AGENTS.md#modeling-references), refresh the
[Saltwind exports](assets_src/vessels/CREDITS.md) and verify all four detail levels and
[both onboard views](AGENTS.md#onboard-cameras) in the game.

### New boat types

- [ ] **Heavy four-engine speedboat.** Add a new high-speed boat with four engines.
  Check how its mass affects acceleration, turning and stopping at speed.
- [ ] **Twin-engine rigid inflatable boat (RIB).** Fit a rigid hull with an inflatable
  rubber collar around the bow and along both sides.

Build both models in [Saltwind](AGENTS.md#model-sourcing) using [real-world references](AGENTS.md#modeling-references).
Verify [both onboard views](AGENTS.md#onboard-cameras) and check that each engine has
its own [matching tachometer and sound source](AGENTS.md#multi-engine-helms).

### На будущее

- [ ] **Make water drops a system of the game.** Today the paint shader draws them as a pattern on the texture
  coordinates of the model, so a rounded edge can stretch a drop into a stroke.
  The game should place the drops on the surface itself, in metres, and add them from spray and rain.
  Do this before the drops for the whole fleet and the rain on glass and hulls below. Both should build on this system.
  Check that drops stay round on edges, have the same size on every boat and at every detail level
  and stay in place when the boat heels.

  [The `sprayBead` shader](shaders/sand.hlsl#L1033-L1106) · [Wetness of the Sport Cruiser](src/sections/Cruiser.h#L213-L222) · [Drops as strokes](devlog/2026-12-23.md#sport-cruiser-rebuilt-deckhouse-and-a-steering-display)

- [ ] **Добавить капли воды на все суда.** Приступить только после завершения работы над всеми моделями.
  Сейчас капли есть только на Sport Cruiser. Использовать его как образец для [остального флота](README.md#harbour-fleet).
  На каждом судне проверить размер капель вблизи и убедиться, что при крене они остаются на месте.

  [Шейдер `sprayBead`](shaders/sand.hlsl#L1033-L1106) · [Размер капель на палубе и подушках](devlog/2026-12-22.md#boats-glass-and-water) · [Модели судов](assets_src/vessels/CREDITS.md)

- [ ] **Доработать систему погоды и параллельно запустить дворники.**
  - [ ] **Дождь на стёклах и корпусе.** На стёклах капли сливаются и стекают струйками.
    На мокром корпусе видны потёки и блики. Эффекты меняются с интенсивностью дождя.
  - [ ] **Дворники.** Синхронизировать движение щёток с очисткой стекла. Из рубки должно быть видно,
    как щётки убирают воду по дуге, а между взмахами на очищенном участке снова собираются капли.

  [Сценарий дождя и шторма](scenarios/water.txt#L75-L88) · [Стёкла и дворники Sport Cruiser](assets_src/vessels/CREDITS.md#L184-L192) · [Текущее состояние дворников](devlog/2026-12-22.md#the-sport-cruisers-glasshouse)

- [ ] **Добавить флаги на суда.** Игрок может выбрать судно, установить на нём флаг и снять его.
  Проверить, что смена флага на одном судне не затрагивает остальные.

  [Флот](README.md#harbour-fleet) · [Модели судов](assets_src/vessels/CREDITS.md) · [Правила работы с моделями](AGENTS.md#model-sourcing)

- [ ] **Replace the eelgrass built in code with Saltwind models.** Today the game bends every blade in the home lagoon
  as its own ribbon. Three beds near the camera took 41 MiB of mesh memory, before their copy for ray tracing.
  A trial with copies of 12 tufts of the same blades freed about 100 MiB with rays on, at the same frame time.
  Build several different tufts in Saltwind with all their detail levels, then place them as instances in the same beds.
  Vary the tufts, their angle, size and tint so that no pattern shows, and keep them leaning with the current.
  Check that the roots sit on the sand, that levels change unnoticed as the camera swims in
  and that memory and frame time by the beds are lower than before.

  [How a blade is built](src/sections/Reef.h#L11-L48) · [Loading the beds by distance](src/sections/EelgrassStream.h) · [Eelgrass views](scenarios/water_eelgrass.txt) · [Rules for models](AGENTS.md#model-sourcing)

- [ ] **Plant the eelgrass in the archipelago.** Do this after the Saltwind tufts above have replaced the grass of
  the home lagoon. The free cruise among the keys has no underwater grass today. Use the same models there.
  Model them with care for this level: study photographs of real eelgrass meadows first and compare the result with them
  side by side. Plant meadows of different shape and density on the sheltered sand, thinning towards their edges,
  with bare sand, reef and boat channels left clear.
  Check the meadows from under the water, from the helm through clear water and from the plane.
  Compare frame time and the size of the browser demo before and after, since the demo ships this level.

  [Archipelago views](scenarios/isles.txt) · [Seabed design rules](README.md#seabed-design-rules) · [The website's demo](README.md#the-websites-demo) · [Modeling references](AGENTS.md#modeling-references)

### Proposals

The current town will be removed, and how the next city is made is still open. These two points do not choose a method.
They are what to weigh when one is chosen, since a finished city costs far more to rework.

- [ ] **Let the city repeat its parts.** Whatever makes the buildings, windows, balconies, railings and wall sections
  should be shared models placed as instances, with enough variants, colours and wear that streets do not repeat.
  For scale: the buildings of the current town are meshes of their own. They and their weatherboards take about
  170 MiB, and ray tracing holds a second copy.

- [ ] **Let the city load by blocks.** The current town stays in memory as a whole. The next one should be divided so that
  only the blocks near the camera are loaded and the rest stand as simple silhouettes, the way the islands of
  the large charts work.

Try both on one block before building more: memory with rays on, frame time, the street from close up, and whether blocks
change unnoticed from the water, from the car and from the plane.

[Loading islands on large charts](README.md#large-chart-experiments) · [Spatial pages](README.md#spatial-pages-on-desktop)

## Направления

| Направление | Описание и материалы | Как проверить |
| --- | --- | --- |
| Free cruise | [Флот и приборы](README.md#harbour-fleet) · [Паруса и водомёты](README.md#jet-propulsion-and-sailing) · [Звук](README.md#listen-to-the-fleet) | [Флот](scenarios/water_fleet.txt) · [Звук](scenarios/water_audio.txt) |
| Strategy и Drive | [Управление флотом](README.md#open-sea-strategy) · [Навигация](README.md#boat-navigation) | [Маршруты](scenarios/strategy_route.txt) · [Ручное управление](scenarios/strategy_drive.txt) |
| Fly | [Полёт на Cay 172](README.md#fly-the-cay-172) · [Модель](assets_src/aircraft/CREDITS.md) | [Полёт](scenarios/strategy_fly.txt) · [Кабина](scenarios/cay172_cabin.txt) |
| Fastback GT | [Управление автомобилем](README.md#drive-the-fastback-gt) · [Модель](assets_src/vehicles/CREDITS.md) | [Поездка](scenarios/water_fastback.txt) |
| Спасательные операции | [Last Light](README.md#last-light) · [Lifeline](README.md#lifeline) | [Last Light](tests/LastLightTests.cpp) · [Lifeline](tests/LifelineTests.cpp) |
| Вода и погода | [Отражения и графика](README.md#views-and-graphics) · [Пена и брызги](devlog/2026-12-23.md#the-spray-at-the-bow) | [Вид с воздуха](scenarios/water_aerial.txt) · [Погода](scenarios/strategy_weather.txt) |
| Острова и растительность | [Tern Spit](README.md#tern-spit) · [Great bay](README.md#great-bay) · [Рельеф дна](README.md#seabed-design-rules) · [Посадки](AGENTS.md#coastal-planting) | [Strand Key](scenarios/strategy_strand.txt) · [Great bay](scenarios/isles_bay.txt) · [Рощи](scenarios/water_groves.txt) |
| Большие карты | [Масштаб и подгрузка островов](README.md#large-chart-experiments) | [Переход между районами](scenarios/strategy_crossing.txt) · [Горизонт](scenarios/strategy_horizon.txt) |

## Разработка

- **Сборка** · [macOS](README.md#play-on-macos) · [Windows](WINDOWS_TEST.md) · [iPhone](README.md#spatial-pages-on-iphone) · [Профили CMake](CMakePresets.json)
- **Код** · [Игровые системы](src/sections/) · [Шейдеры](shaders/) · [Работа с Quench](README.md#develop-the-game-and-engine-together)
- **Saltwind** · [Правила импорта](AGENTS.md#model-sourcing) · [Инструменты](tools/assets/) · [Экспорты](assets_src/) · [Суда](assets_src/vessels/CREDITS.md) · [Растительность](assets_src/vegetation/CREDITS.md) · [Материалы](assets_src/materials/CREDITS.md)
- **Проверки** · [Тесты](tests/) · [Игровые сценарии](scenarios/) · [Статус после перехода на Quench 0.35.0](devlog/2026-12-23.md#quench-0350-1145)
- **Производительность** · [Флот и берег](README.md#measuring-fleet-and-shoreline-costs) · [Подгрузка геометрии](README.md#measuring-page-streaming) · [Сценарии замеров](scenarios/bench/)
- **Видео** · [Съёмка демо и проморолика](studio/README.md) · [Результаты съёмки](devlog/2026-12-23.md#the-films-once-more-1130)

## История

[Журнал разработки](devlog/) · [Изменения в 0.32.0](docs/releases/v0.32.0.md) · [Все выпуски](docs/releases/)
