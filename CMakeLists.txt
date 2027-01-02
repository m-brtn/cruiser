cmake_minimum_required(VERSION 3.28)
# macOS 14 is the engine's minimum (its metallibs); the iOS presets set 26.0.
if(CMAKE_HOST_APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 14.0 CACHE STRING "Minimum macOS version" FORCE)
endif()
project(Cruiser VERSION 0.34.1 LANGUAGES C CXX)
# A sandbox can block CMake's sysctl probe. Keep native compiler flags stable
# across reconfiguration while respecting toolchains and universal builds.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND NOT CMAKE_CROSSCOMPILING AND NOT CMAKE_OSX_ARCHITECTURES
   AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "^(arm64|x86_64)$")
    set(CMAKE_OSX_ARCHITECTURES "${CMAKE_HOST_SYSTEM_PROCESSOR}")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The engine at a pinned commit. Working on the engine at the same time: configure with
# -DFETCHCONTENT_SOURCE_DIR_QUENCH=<engine checkout>.
include(FetchContent)
FetchContent_Declare(quench
    GIT_REPOSITORY https://github.com/m-brtn/Quench.git
    GIT_TAG 933743d37d7ec1097d37b4a2cbcf18ad81b60a99) # Quench 0.47.2 with marine rain, varied chop in a lee and surf in tongues
FetchContent_MakeAvailable(quench)

# The host tool folds identical model textures after Quench has chosen
# the target platform's encoding and generated all mip levels.
if(NOT CMAKE_CROSSCOMPILING AND NOT EMSCRIPTEN)
    add_executable(cruiser_pack_models tools/PackModels.cpp)
    target_link_libraries(cruiser_pack_models PRIVATE quench_assets)
    set(pack_models cruiser_pack_models)
else()
    set(CRUISER_HOST_PACK_MODELS "${CMAKE_CURRENT_SOURCE_DIR}/build/host-tools/cruiser_pack_models"
        CACHE FILEPATH "Host cruiser_pack_models built with the host-tools preset")
    set(pack_models "${CRUISER_HOST_PACK_MODELS}")
endif()
if(QUENCH_HEADLESS)
    return()
endif()

# The game for the website: the great bay and the archipelago, five craft and only the assets they use.
option(CRUISER_ISLES "Build the great bay and the archipelago with six craft, without the town" OFF)

include(assets_src/vessels/models.cmake)
include(assets_src/yard/models.cmake)
# The built places that come as a plan, as in SitePlan::places: the port and the harbour of the yard. Plan and models come from
# tools/assets/import_port.py. Another folder that holds port/ or harbour/ tries out an export before it is installed.
# Without models a place is its ground alone. An empty CRUISER_PORT leaves out all of them, and the map stays as it was
# drawn. The website takes them with the smaller textures of its other models.
set(CRUISER_PORT "${CMAKE_CURRENT_SOURCE_DIR}/assets_src" CACHE PATH "Folder with port/port.txt, harbour/harbour.txt and their models")
set(port_models)
set(harbour_models)
include("${CRUISER_PORT}/port/models.cmake" OPTIONAL)
include("${CRUISER_PORT}/harbour/models.cmake" OPTIONAL)
set(place_models ${port_models} ${harbour_models})
# The large ships, ShipPlan.h. Another folder that holds ships/ tries out an export of tools/assets/import_ships.py.
set(CRUISER_SHIPS "${CMAKE_CURRENT_SOURCE_DIR}/assets_src" CACHE PATH "Folder with ships/ships.txt and its models")
include("${CRUISER_SHIPS}/ships/models.cmake")
set(finish_colors
             strand/great-bay-plants.png
             materials/rock_face_03_diff_4k.jpg
             materials/plaster_color.jpg materials/limestone_color.jpg
             materials/wood_color.jpg materials/foliage_color.jpg
             materials/liveries/angler-sunset.png materials/liveries/jet-sakura.png
             materials/liveries/sport-polar.png materials/liveries/cay-sky.png
             materials/liveries/jet-royal.png materials/liveries/bowrider-obsidian.png
             materials/liveries/squall-sprint.png materials/liveries/squall-apex.png
             materials/liveries/pilot-carbon.png materials/liveries/pilot-sign.png
             materials/cruiser_enamel_a.png materials/marine/marine_console.png materials/marine/marine_bridge.png
             materials/marine/marine_pilot_sole_a.png materials/marine/marine_pilot_grit_a.png
             materials/marine/marine_pilot_belting_a.png
             materials/marine/marine_pilot_grp_a.png materials/marine/marine_pilot_buoy_a.png
             materials/marine/marine_pilot_bands_a.png materials/marine/marine_pilot_brush_a.png
             materials/marine/marine_pilot_boarding_a.png
             materials/marine/marine_pilot_tach.png materials/marine/marine_pilot_chart.png
             materials/marine/helm_express_day.png materials/marine/helm_express_night.png
             materials/marine/helm_yacht_day.png materials/marine/helm_yacht_night.png
             materials/marine/marine_outboard.png materials/marine/marine_rivaro.png materials/marine/marine_rivaro_sail.png
             materials/marine/marine_wheelhouse.png
             materials/marine/marine_locker_a.png materials/marine/marine_joinery_a.png
             materials/marine/marine_bluefin_a.png materials/marine/marine_canvas_a.png
             materials/marine/marine_step_a.png materials/marine/marine_angler.png
             materials/marine/marine_saddle.png
             materials/marine/marine_lounge_a.png materials/marine/marine_lounge_dials.png
             materials/marine/marine_braid_a.png
             materials/marine/marine_squall_collar_a.png materials/marine/marine_squall_faces_a.png
             materials/marine/marine_squall_marks_a.png materials/marine/marine_squall_trim_a.png
             materials/marine/marine_saltwind400_a.png
             materials/marine/marine_timber_a.png materials/marine/marine_vinyl_a.png materials/marine/marine_scales.png
             materials/marine/marine_coat_a.png materials/marine/marine_grip_a.png materials/marine/marine_deck_a.png materials/marine/cedar_a.png
             materials/marine/sloop_main.png materials/marine/sloop_jib.png materials/marine/mistral.png
             materials/marine/tiki_main.png materials/marine/tiki_jib.png)
set(finish_data materials/marine/helm_express_transfer.png materials/marine/helm_yacht_transfer.png
                  materials/marine/traffic-bay-sunreach.png materials/marine/traffic-ro-ro-channel.png
                  materials/marine/traffic-ship-hesperine.png
                  materials/marine/traffic-ship-hesperine-watch.png
                  materials/marine/traffic-ship-hesperine-pantry.png
                  materials/marine/traffic-ship-hesperine-pool-bar.png
                  materials/cruiser_stainless_mr.png materials/cruiser_vinyl_mr.png
                  materials/marine/marine_locker_n.png materials/marine/marine_joinery_n.png
                  materials/marine/marine_bluefin_n.png materials/marine/marine_canvas_n.png
                  materials/marine/marine_bridge_n.png materials/marine/marine_lounge_n.png
                  materials/marine/marine_braid_n.png
                  materials/marine/marine_squall_collar_n.png materials/marine/marine_squall_trim_n.png
                  materials/marine/marine_deck_n.png materials/marine/marine_vinyl_n.png
                  materials/marine/marine_timber_n.png materials/marine/marine_step_n.png
                  materials/marine/marine_pilot_sole_n.png materials/marine/marine_pilot_grit_n.png
                  materials/marine/marine_pilot_belting_n.png
                  materials/marine/marine_pilot_grp_n.png materials/marine/marine_pilot_grp_mr.png
                  materials/marine/marine_pilot_buoy_n.png materials/marine/marine_pilot_buoy_mr.png
                  materials/marine/marine_pilot_brush_n.png materials/marine/marine_pilot_brush_mr.png
                  materials/marine/marine_pilot_bands_n.png materials/marine/marine_pilot_bands_mr.png
                  materials/marine/marine_pilot_sign_n.png materials/marine/marine_pilot_sign_mr.png
                  materials/marine/marine_pilot_boarding_n.png
                  materials/marine/marine_grip_n.png
                  materials/marine/sloop_main_n.png materials/marine/sloop_jib_n.png
                  materials/marine/tiki_main_n.png materials/marine/tiki_jib_n.png
                  materials/registrations.png
                  materials/rock_face_03_arm_2k.jpg materials/rock_face_03_nor_gl_4k.jpg
                  materials/plaster_mr.jpg materials/plaster_normal.jpg materials/limestone_mr.jpg materials/limestone_normal.jpg
                  materials/wood_mr.jpg materials/wood_normal.jpg
                  materials/foliage_normal.jpg
                  strand/great-bay-ground.png strand/great-bay-relief.png)
set(finish_files yard/yard.txt yard/CREDITS.md vessels/CREDITS.md
          strand/placement.txt strand/tern-spit.txt strand/CREDITS.md
          strand/lagoon-garden.txt strand/tern-garden.txt strand/trial-ledge.txt strand/great-bay.survey
          strand/great-bay.plants
          aircraft/CREDITS.md materials/CREDITS.md saltmarsh/House-Credits.md vegetation/CREDITS.md
          sounds/CREDITS.md)
set(profile "${CMAKE_CURRENT_SOURCE_DIR}/assets_src/materials/marine/bindings.txt")
set(cook_options)
if(CRUISER_ISLES)
    set(isles_vessels "^vessels/(jet-190|angler|sport-cruiser|bowrider|squall-33|saltwind-400)-")
    list(FILTER cruiser_vessels INCLUDE REGEX "${isles_vessels}")
    # The yacht finishes stay: the Sport Cruiser and the helms share them.
    set(unused "materials/(plaster|limestone|wood|foliage)|marine/(sloop|tiki|mistral|cedar|helm_yacht|marine_joinery|marine_locker|marine_rivaro_sail|marine_pilot_)|great-bay-(plants|relief)")
    list(FILTER finish_colors EXCLUDE REGEX "${unused}")
    # Angler shares Gale 38's radio.
    list(APPEND finish_colors materials/marine/marine_pilot_chart.png)
    list(FILTER finish_data EXCLUDE REGEX "${unused}")
    list(FILTER finish_files EXCLUDE REGEX "-garden|tern-spit|trial-ledge")
    # Keep the slots of the packed models, the tool rejects any others.
    file(STRINGS "${profile}" slots REGEX "${isles_vessels}")
    list(JOIN slots "\n" slot_lines)
    set(profile "${CMAKE_CURRENT_BINARY_DIR}/bindings.txt")
    file(CONFIGURE OUTPUT "${profile}" CONTENT "@slot_lines@\n" @ONLY)
    # One small download for desktops and phones, transcoded to what the browser samples.
    set(CRUISER_TEXTURE_SIZE 1024 CACHE STRING "Largest texture side in the archipelago build")
    set(pack_options --compact)
    set(cook_options TEXTURE_FORMAT basis TEXTURE_MAX_SIZE ${CRUISER_TEXTURE_SIZE})
endif()
quench_cook_assets(cruiser_finishes SOURCE_DIR assets_src TEXTURES ${finish_colors} DATA_TEXTURES ${finish_data}
    FILES ${finish_files} ${cook_options})
set(place_files)
foreach(place port harbour)
    foreach(file ${place}/${place}.txt ${place}/${place}.light ${place}/CREDITS.md)
        if(EXISTS "${CRUISER_PORT}/${file}")
            list(APPEND place_files ${file})
        endif()
    endforeach()
    # A place that an earlier CRUISER_PORT had would stay in the built game, as ground and quays without models.
    if(NOT EXISTS "${CRUISER_PORT}/${place}/${place}.txt")
        file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/quench_cooked/cruiser_port_plan/${place}/${place}.txt"
                    "${CMAKE_CURRENT_BINARY_DIR}/assets/${place}/${place}.txt")
    endif()
    # And so would the light of lamps that are gone.
    if(NOT EXISTS "${CRUISER_PORT}/${place}/${place}.light")
        file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/quench_cooked/cruiser_port_plan/${place}/${place}.light"
                    "${CMAKE_CURRENT_BINARY_DIR}/assets/${place}/${place}.light")
    endif()
endforeach()
set(port_plan)
if(place_files)
    set(port_plan cruiser_port_plan)
    quench_cook_assets(cruiser_port_plan SOURCE_DIR "${CRUISER_PORT}" FILES ${place_files})
endif()
quench_cook_assets(cruiser_ship_plan SOURCE_DIR "${CRUISER_SHIPS}" FILES ships/ships.txt ships/CREDITS.md)
set(bay_pictures)
if(CRUISER_ISLES)
    # Sheets of forty small pictures of plants. At the size of the other textures a tree would have 64 pixels.
    quench_cook_assets(cruiser_bay_pictures SOURCE_DIR assets_src TEXTURES strand/great-bay-plants.png
        DATA_TEXTURES strand/great-bay-relief.png TEXTURE_FORMAT basis TEXTURE_MAX_SIZE 2560)
    set(bay_pictures cruiser_bay_pictures)
endif()
# All four authored meshes bind the same rig. Cook the clips only once.
set(gull wildlife/lesser-black-backed-gull)
quench_cook_assets(cruiser_wildlife SOURCE_DIR assets_src SKELETONS ${gull}-lod0.glb ANIMATIONS ${gull}-lod0.glb)
set(cruiser_models
    ${gull}-lod0.glb ${gull}-lod1.glb ${gull}-lod2.glb ${gull}-lod3.glb
    ${yard_models} ${cruiser_vessels} strand/strand-key-lod0.glb strand/strand-branch-lod0.glb strand/tern-spit-lod0.glb
    strand/corals.glb strand/reef-lagoon.glb strand/reef-lip.glb
    strand/strand-grass-lod0.glb strand/strand-grass-lod1.glb
    strand/strand-grass-lod2.glb strand/strand-grass-lod3.glb
    strand/strand-daisies-lod0.glb strand/strand-daisies-lod1.glb
    strand/strand-daisies-lod2.glb strand/strand-daisies-lod3.glb
    strand/weather-radome-lod0.glb strand/weather-radome-lod1.glb strand/weather-radome-lod2.glb strand/weather-radome-lod3.glb
    strand/summit-tower-lod0.glb strand/summit-tower-lod1.glb strand/summit-tower-lod2.glb strand/summit-tower-lod3.glb
    strand/antenna-mast-lod0.glb strand/antenna-mast-lod1.glb strand/antenna-mast-lod2.glb strand/antenna-mast-lod3.glb
    strand/radar-compound-lod0.glb strand/radar-compound-lod1.glb strand/radar-compound-lod2.glb strand/radar-compound-lod3.glb
    strand/mast-compound-lod0.glb strand/mast-compound-lod1.glb strand/mast-compound-lod2.glb strand/mast-compound-lod3.glb
    strand/eelgrass-1-lod0.glb strand/eelgrass-1-lod1.glb strand/eelgrass-1-lod2.glb strand/eelgrass-1-lod3.glb
    strand/eelgrass-2-lod0.glb strand/eelgrass-2-lod1.glb strand/eelgrass-2-lod2.glb strand/eelgrass-2-lod3.glb
    strand/eelgrass-3-lod0.glb strand/eelgrass-3-lod1.glb strand/eelgrass-3-lod2.glb strand/eelgrass-3-lod3.glb
    strand/eelgrass-4-lod0.glb strand/eelgrass-4-lod1.glb strand/eelgrass-4-lod2.glb strand/eelgrass-4-lod3.glb
    strand/reef-cleft-lod0.glb strand/reef-cleft-lod1.glb strand/reef-cleft-lod2.glb strand/reef-cleft-lod3.glb
    strand/reef-scarp-lod0.glb strand/reef-scarp-lod1.glb strand/reef-scarp-lod2.glb strand/reef-scarp-lod3.glb
    strand/reef-spur-lod0.glb strand/reef-spur-lod1.glb strand/reef-spur-lod2.glb strand/reef-spur-lod3.glb
    aircraft/Cay172Flight.glb aircraft/Cay172Flight-lod1.glb
    aircraft/Cay172Flight-lod2.glb aircraft/Cay172Flight-lod3.glb aircraft/Cay172-Shutter.glb
    vegetation/groves.glb vegetation/garden.glb vegetation/highland-vegetation.glb
    vegetation/highland.glb
    vegetation/coastal-shrub-1-lod0.glb vegetation/coastal-shrub-1-lod3.glb
    vegetation/coastal-shrub-2-lod0.glb vegetation/coastal-shrub-2-lod3.glb
    vegetation/coastal-shrub-3-lod0.glb vegetation/coastal-shrub-3-lod3.glb
    vegetation/sea-oats-1-lod0.glb vegetation/sea-oats-2-lod0.glb vegetation/sea-oats-3-lod0.glb
    vegetation/sea-oats-1-lod3.glb vegetation/sea-oats-2-lod3.glb vegetation/sea-oats-3-lod3.glb
    vehicles/GTBody.glb vehicles/GTWheel.glb vehicles/GTCaliper.glb vehicles/GTBrake.glb vehicles/GTReverse.glb)
if(CRUISER_ISLES)
    list(FILTER cruiser_models EXCLUDE REGEX "^vehicles/|vegetation/garden|strand/(tern-spit|corals|reef-(lagoon|lip))")
endif()
# The mobile and desktop distance bands select authored members directly.
# A second simplification inside each member wastes space and can break
# a skinned sail. Only the house requests internal levels by number.
quench_cook_assets(cruiser_leaves SOURCE_DIR assets_src MODELS ${cruiser_models} MODEL_OPTIONS --lods 1
    ${cook_options})
get_target_property(raw_dir cruiser_leaves QUENCH_COOK_OUTPUT_DIR)
if(place_models)
    quench_cook_assets(cruiser_port SOURCE_DIR "${CRUISER_PORT}" OUTPUT_DIR "${raw_dir}" MODELS ${place_models}
        MODEL_OPTIONS --lods 1 ${cook_options})
    list(APPEND cruiser_models ${place_models})
    set(port_target cruiser_port)
endif()
quench_cook_assets(cruiser_ships SOURCE_DIR "${CRUISER_SHIPS}" OUTPUT_DIR "${raw_dir}" MODELS ${ship_models}
    MODEL_OPTIONS --lods 1 ${cook_options})
list(APPEND cruiser_models ${ship_models})
list(APPEND port_target cruiser_ships)
if(NOT CRUISER_ISLES)
    set(house_source saltmarsh/Saltmarsh.glb)
    quench_cook_assets(cruiser_house SOURCE_DIR assets_src OUTPUT_DIR "${raw_dir}" MODELS ${house_source})
    list(APPEND cruiser_models "${house_source}")
    set(house_target cruiser_house)
endif()

# Keep the raw cook separate so individual models can be rebuilt in parallel
# without racing another LOD for ownership of an image.
set(bundle_dir "${CMAKE_CURRENT_BINARY_DIR}/quench_cooked/cruiser_shared")
set(model_index "${CMAKE_CURRENT_BINARY_DIR}/models.txt")
get_target_property(finish_dir cruiser_finishes QUENCH_COOK_OUTPUT_DIR)
list(TRANSFORM cruiser_models REPLACE "[.]glb$" ".qmodel" OUTPUT_VARIABLE cooked_models)
list(SORT cooked_models)
list(JOIN cooked_models "\n" model_lines)
file(CONFIGURE OUTPUT "${model_index}" CONTENT "@model_lines@\n" @ONLY)
list(TRANSFORM cooked_models PREPEND "${raw_dir}/")
# The command orders the native packer before this step. Only changes to the
# packing rules, model format or inputs should invalidate the shared textures.
set(pack_sources tools/PackModels.cpp src/sections/SailPrint.h
    "${quench_SOURCE_DIR}/include/quench/assets/Model.h" "${quench_SOURCE_DIR}/src/assets/Model.cpp")
add_custom_command(OUTPUT "${bundle_dir}.stamp"
    COMMAND ${CMAKE_COMMAND} -E rm -rf "${bundle_dir}"
    COMMAND "${pack_models}" "${raw_dir}" "${bundle_dir}" "${model_index}" "${profile}" "${finish_dir}" ${pack_options}
    COMMAND ${CMAKE_COMMAND} -E touch "${bundle_dir}.stamp"
    DEPENDS ${pack_sources} cruiser_leaves ${house_target} ${port_target} cruiser_finishes "${model_index}" "${profile}" ${cooked_models}
    COMMENT "Sharing identical model textures"
    VERBATIM)
add_custom_target(cruiser_shared DEPENDS "${bundle_dir}.stamp")
set_target_properties(cruiser_shared PROPERTIES QUENCH_COOK_OUTPUT_DIR "${bundle_dir}")
# Where a bird could stand on each model of the map. A step of its own, so that a new rule does not pack all textures again.
set(perch_dir "${CMAKE_CURRENT_BINARY_DIR}/quench_cooked/cruiser_perches")
add_custom_command(OUTPUT "${perch_dir}/strand/perches.bin"
    COMMAND "${pack_models}" --perches "${raw_dir}" "${perch_dir}" "${model_index}"
    DEPENDS ${pack_sources} tools/MeasurePerches.h src/sections/PerchModel.h cruiser_leaves ${port_target} "${model_index}" ${cooked_models}
    COMMENT "Measuring perches on the models"
    VERBATIM)
add_custom_target(cruiser_perches DEPENDS "${perch_dir}/strand/perches.bin")
set_target_properties(cruiser_perches PROPERTIES QUENCH_COOK_OUTPUT_DIR "${perch_dir}")
# Recordings from Saltwind's Library/sounds, by collection.
file(GLOB cruiser_recordings CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/assets_src"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets_src/sounds/*/*.wav")
if(EMSCRIPTEN)
    # The website has its own cover and never enters the main menu.
    list(FILTER cruiser_recordings EXCLUDE REGEX "^sounds/(menu-buttons|still-current)/")
endif()
if(CRUISER_ISLES)
    list(FILTER cruiser_recordings EXCLUDE REGEX "^sounds/pilot-engine/")
endif()
quench_cook_assets(cruiser_sounds SOURCE_DIR assets_src SOUNDS ${cruiser_recordings})
# The website has its own cover and never enters the studio.
set(menu_assets)
if(NOT EMSCRIPTEN)
    # MainMenu uploads RGBA8 pixels for the UI. Quench can decode BC7
    # on the CPU, but the default iOS texture format (ASTC) needs the GPU.
    quench_cook_assets(cruiser_stage SOURCE_DIR assets_src MODELS menu/cyclorama.glb
        TEXTURES menu/makers.png menu/swatches.png
        TEXTURE_FORMAT bc7 FILES menu/CREDITS.md)
    list(APPEND menu_assets cruiser_stage)
endif()
# The licences the About panel shows, copied into the demo's assets.
quench_cook_assets(cruiser_licences SOURCE_DIR ${quench_SOURCE_DIR} FILES LICENSE THIRD_PARTY_LICENSES)

# The commit the About panel shows: demo_build_info.h, written at build time and only when the commit changes.
set(demo_build_info_dir ${CMAKE_CURRENT_BINARY_DIR}/build_info)
add_custom_target(cruiser_build_info
    COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUTPUT=${demo_build_info_dir}/demo_build_info.h
            -P ${CMAKE_CURRENT_SOURCE_DIR}/BuildInfo.cmake
    BYPRODUCTS ${demo_build_info_dir}/demo_build_info.h
    COMMENT "Checking the demo's build info"
    VERBATIM)


set(web_page "")
if(CRUISER_ISLES)
    set(web_page WEB_PAGE web/shell.html) # the website's loading screen
endif()
quench_add_game(cruiser
    NAME "Cruiser: Saltbay"
    ${web_page}
    BUNDLE_ID org.quench.demo.cruiser
    ICON icon/icon.png
    ASSETS assets
    ORIENTATIONS all
    COOKED_ASSETS cruiser_shared cruiser_perches cruiser_wildlife cruiser_finishes ${port_plan} cruiser_ship_plan ${bay_pictures} cruiser_sounds cruiser_licences ${menu_assets}
    SOURCES src/Camera.cpp src/Checks.cpp src/Common.cpp src/Geometry.cpp src/Demo.cpp src/GraphicsPanel.cpp src/MainMenu.cpp src/BoatShow.cpp src/MenuChart.cpp src/MenuButtons.cpp src/MenuGlass.cpp src/Slices.cpp
            src/Modes.cpp src/Settings.cpp src/Ui.cpp src/sections/HarbourBoat.cpp src/sections/Fastback.cpp
            src/sections/FastbackModel.cpp src/sections/GreatBay.cpp src/sections/BayShelter.cpp src/sections/BaySurf.cpp src/sections/SurfSound.cpp src/sections/SurfSand.cpp src/sections/SaltwindYard.cpp src/sections/Site.cpp src/sections/Port.cpp src/sections/PortNight.cpp src/sections/SitePlan.cpp src/sections/SiteGround.cpp src/sections/Ships.cpp src/sections/ShipPlan.cpp src/sections/BayWoods.cpp src/sections/BayStands.cpp src/sections/BayBodies.cpp src/sections/BaySolids.cpp src/sections/BayGrass.cpp
            src/sections/WaterSection.cpp src/sections/PauseMenu.cpp src/sections/HelmConsole.cpp
            src/sections/BayGulls.cpp src/sections/BayHabitat.cpp src/sections/GullFlock.cpp src/sections/GullCoast.cpp
            src/sections/StrategyControls.cpp src/sections/StrategyLifeline.cpp
            src/sections/LastLightChart.cpp
            src/sections/SpitChart.cpp
            src/sections/LastLightDisplay.cpp)
target_link_libraries(cruiser PRIVATE quench_render quench_physics quench_animation quench_ui quench_meshoptimizer)
if(NOT CMAKE_CROSSCOMPILING AND NOT EMSCRIPTEN AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    # TARGET_FILE_DIR gives the desktop staging path without pulling in the executable.
    get_target_property(sound_dir cruiser_sounds QUENCH_COOK_OUTPUT_DIR)
    add_custom_target(cruiser_update_sounds
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different "${sound_dir}/sounds"
                "$<TARGET_FILE_DIR:cruiser>/assets/sounds"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets_src/sounds/CREDITS.md"
                "$<TARGET_FILE_DIR:cruiser>/assets/sounds/CREDITS.md"
        COMMENT "Updating recordings and sound credits"
        VERBATIM)
    add_dependencies(cruiser_update_sounds cruiser_sounds)
endif()
set(CRUISER_START "" CACHE STRING "Cruise to open in a no-argument demo build")
if(CRUISER_START)
    if(NOT CRUISER_START MATCHES "^(rescue|angler|pilot|saltbay|saltmarsh|bowrider|yacht|jet|spark|sloop|tiki|thunder|squall|cay172|fastback)$")
        message(FATAL_ERROR "Unknown CRUISER_START cruise: ${CRUISER_START}")
    endif()
    set_property(SOURCE src/Demo.cpp APPEND PROPERTY COMPILE_DEFINITIONS CRUISER_START="${CRUISER_START}")
endif()

if(CRUISER_ISLES)
    set_property(SOURCE src/Demo.cpp src/MainMenu.cpp src/BoatShow.cpp src/MenuChart.cpp src/sections/WaterSection.cpp src/sections/PauseMenu.cpp APPEND PROPERTY COMPILE_DEFINITIONS CRUISER_ISLES_ONLY=1)
endif()

# Quench merges the asset folders incrementally. A map that now shares a
# path with another mesh can otherwise survive in the old package forever.
if(EMSCRIPTEN OR (CMAKE_SYSTEM_NAME STREQUAL "iOS" AND CMAKE_GENERATOR STREQUAL "Xcode"))
    set(stage_dir "${CMAKE_CURRENT_BINARY_DIR}/quench_game/cruiser/assets")
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    set(stage_dir "$<TARGET_BUNDLE_DIR:cruiser>/assets")
else()
    set(stage_dir "$<TARGET_FILE_DIR:cruiser>/assets")
endif()
add_custom_target(cruiser_reconcile_assets
    COMMAND ${CMAKE_COMMAND} "-DSTAGE=${stage_dir}" "-DCOOK=${raw_dir}" "-DPACK=${bundle_dir}"
            "-DFINISH=${finish_dir}" "-DPLAIN=${CMAKE_CURRENT_SOURCE_DIR}/assets"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/RetireModels.cmake"
    DEPENDS cruiser_shared cruiser_finishes
    VERBATIM)
if(TARGET cruiser_assets)
    add_dependencies(cruiser_assets cruiser_reconcile_assets)
else()
    add_dependencies(cruiser_bundle cruiser_reconcile_assets)
endif()
target_include_directories(cruiser PRIVATE src ${demo_build_info_dir})
target_compile_definitions(cruiser PRIVATE QUENCH_DEMO_CONFIG="$<CONFIG>")
add_dependencies(cruiser cruiser_build_info)
# Keep local overrides of older Quench versions usable for comparisons.
file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/Renderer.h" cluster_lod_api REGEX "bool gpuClusterLod")
if(cluster_lod_api)
    target_compile_definitions(cruiser PRIVATE CRUISER_CLUSTER_LOD=1)
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "iOS" AND CMAKE_GENERATOR STREQUAL "Xcode")
    set(CRUISER_HOST_BAKE_PAGES "" CACHE FILEPATH "Optional macOS cruiser_bake_pages from this checkout")
    if(CRUISER_HOST_BAKE_PAGES)
        if(NOT EXISTS "${CRUISER_HOST_BAKE_PAGES}" OR NOT cluster_lod_api)
            message(FATAL_ERROR "iOS pages require a host cruiser_bake_pages executable and Quench cluster LOD")
        endif()
        set(ios_page_baker "${CRUISER_HOST_BAKE_PAGES}")
    endif()
endif()
if(cluster_lod_api AND NOT CRUISER_ISLES AND (NOT CMAKE_CROSSCOMPILING OR ios_page_baker))
    file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/MeshStream.h" page_api REGEX "bakePages")
    if(ios_page_baker AND NOT page_api)
        message(FATAL_ERROR "This Quench checkout cannot stream spatial pages")
    endif()
    if(page_api)
        file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/MeshStream.h" branch_api REGEX "bakeBranch")
        if(ios_page_baker)
            # Quench copies the staged assets into the bundle before Xcode signs it.
            set(page_baker "${ios_page_baker}")
            set(page_destination "${CMAKE_CURRENT_BINARY_DIR}/quench_game/cruiser/assets/pages")
        else()
            add_executable(cruiser_bake_pages tools/BakeCoast.cpp src/Geometry.cpp)
            target_include_directories(cruiser_bake_pages PRIVATE src)
            target_link_libraries(cruiser_bake_pages PRIVATE quench_render quench_app quench_meshoptimizer)
            if(branch_api)
                target_compile_definitions(cruiser_bake_pages PRIVATE CRUISER_BRANCHES=1)
            endif()
            set(page_baker cruiser_bake_pages)
            set(page_destination "$<TARGET_FILE_DIR:cruiser>/assets/pages")
        endif()
        file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/Scene.h" compact_api REGEX "bool compactVertices")
        if(compact_api)
            target_compile_definitions(cruiser PRIVATE CRUISER_COMPACT_VERTICES=1)
        endif()
        if(branch_api)
            target_compile_definitions(cruiser PRIVATE CRUISER_BRANCHES=1)
        endif()
        set(page_dir "${CMAKE_CURRENT_BINARY_DIR}/quench_cooked/cruiser_pages")
        set(house_file "${raw_dir}/saltmarsh/Saltmarsh.qmodel")
        add_custom_command(OUTPUT "${page_dir}/baked.stamp"
            COMMAND "${page_baker}" "${house_file}" "${page_dir}"
            COMMAND ${CMAKE_COMMAND} -E touch "${page_dir}/baked.stamp"
            DEPENDS "${page_baker}" cruiser_house "${house_file}"
            VERBATIM)
        add_custom_target(cruiser_pages
            COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${page_dir}" "${page_destination}"
            DEPENDS "${page_dir}/baked.stamp"
            VERBATIM)
        if(ios_page_baker)
            add_dependencies(cruiser_assets cruiser_pages)
        else()
            add_dependencies(cruiser cruiser_pages)
        endif()
        target_compile_definitions(cruiser PRIVATE CRUISER_PAGES=1)
        file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/MeshStream.h" feedback_api REGEX "bool requestCluster")
        if(feedback_api)
            target_compile_definitions(cruiser PRIVATE CRUISER_CLUSTER_FEEDBACK=1)
            file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/Renderer.h" gpu_page_api REGEX "bool gpuPageRequests")
            if(gpu_page_api)
                target_compile_definitions(cruiser PRIVATE CRUISER_GPU_PAGE_FEEDBACK=1)
            endif()
        endif()
    endif()
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    target_sources(cruiser PRIVATE PrivacyInfo.xcprivacy)
    set_source_files_properties(PrivacyInfo.xcprivacy PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    # The store's delivery number is independent of the engine's public version. Apply this during configure,
    # so Xcode's automatic CMake regeneration cannot discard a local plist edit before archiving.
    set(CRUISER_IOS_BUILD_NUMBER "246.7" CACHE STRING "App Store delivery number for the iOS demo")
    if(NOT CRUISER_IOS_BUILD_NUMBER MATCHES "^[0-9]+(\\.[0-9]+)?(\\.[0-9]+)?$")
        message(FATAL_ERROR "CRUISER_IOS_BUILD_NUMBER must contain one to three numeric components")
    endif()
    set(demo_plist ${CMAKE_CURRENT_BINARY_DIR}/quench_game/cruiser/Info.plist)
    file(READ ${demo_plist} demo_plist_content)
    string(REPLACE "<key>CFBundleVersion</key>\n    <string>${PROJECT_VERSION}</string>"
        "<key>CFBundleVersion</key>\n    <string>${CRUISER_IOS_BUILD_NUMBER}</string>"
        demo_plist_content "${demo_plist_content}")
    # The standalone demo contains no non-exempt encryption.
    string(REPLACE "<key>LSRequiresIPhoneOS</key>"
        "<key>ITSAppUsesNonExemptEncryption</key>\n    <false/>\n    <key>LSRequiresIPhoneOS</key>"
        demo_plist_content "${demo_plist_content}")
    file(WRITE ${demo_plist} "${demo_plist_content}")
    if(CMAKE_GENERATOR STREQUAL "Xcode")
        # CMake's non-installed executables otherwise produce an empty Xcode archive.
        set_target_properties(cruiser PROPERTIES
            XCODE_ATTRIBUTE_SKIP_INSTALL NO
            XCODE_ATTRIBUTE_INSTALL_PATH "$(LOCAL_APPS_DIR)")
    endif()
endif()
quench_add_shaders(cruiser NAME demo_turbo SOURCE shaders/turbo.hlsl
    ENTRIES fullscreen_vs:vertex turbo_fs:fragment)
quench_add_shaders(cruiser NAME demo_menu SOURCE shaders/menu.hlsl
    ENTRIES fullscreen_vs:vertex menu_fs:fragment blur_fs:fragment helm_fs:fragment dissolve_fs:fragment)
quench_add_shaders(cruiser NAME demo_search SOURCE shaders/search.hlsl
    ENTRIES fullscreen_vs:vertex search_fs:fragment)
quench_add_shaders(cruiser NAME demo_checker SOURCE shaders/checker.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_ray_hits(cruiser NAME demo_hits SURFACES shaders/checker.hlsl shaders/inlay.hlsl shaders/bridge.hlsl
    shaders/canopy.hlsl shaders/coast_hit.hlsl shaders/port_hit.hlsl)
# Allow a local override pointing at a checkout before the visibility controls.
if(EXISTS "${quench_SOURCE_DIR}/shaders/quench/SurfaceDeform.hlsli")
    target_compile_definitions(cruiser PRIVATE CRUISER_VISIBILITY=1)
    set(cruiser_deform surface_deform_cs:compute)
endif()
quench_add_shaders(cruiser NAME demo_plants SOURCE shaders/plants.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_shadow_vs:vertex ${cruiser_deform})
quench_add_shaders(cruiser NAME demo_garden SOURCE shaders/garden.hlsl
    ENTRIES surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment)
quench_add_shaders(cruiser NAME demo_canopy SOURCE shaders/canopy.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_shadow_vs:vertex ${cruiser_deform})
quench_add_shaders(cruiser NAME demo_propwash SOURCE shaders/propwash.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_plume SOURCE shaders/plume.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment
        dry_vs:vertex dry_fs:fragment)
quench_add_shaders(cruiser NAME demo_silt SOURCE shaders/silt.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_bowwater SOURCE shaders/bowwater.hlsl
    ENTRIES bow_vs:vertex bow_fs:fragment)
quench_add_shaders(cruiser NAME demo_wetglass SOURCE shaders/wetglass.hlsl
    ENTRIES drop_vs:vertex drop_fs:fragment fine_vs:vertex fine_fs:fragment pane_vs:vertex pane_fs:fragment)
quench_add_shaders(cruiser NAME demo_bowfan SOURCE shaders/bowfan.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_slam SOURCE shaders/slam.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_cayprop SOURCE shaders/cayprop.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_shore SOURCE shaders/shore.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_bay SOURCE shaders/bay.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_baywood SOURCE shaders/baywood.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment
            surface_shadow_vs:vertex surface_shadow_fs:fragment)
quench_add_shaders(cruiser NAME demo_gull SOURCE shaders/gull.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_yard SOURCE shaders/yard.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment
            surface_local_shadows_fs:fragment surface_shadow_vs:vertex)
quench_add_shaders(cruiser NAME demo_port SOURCE shaders/port.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_vehicle SOURCE shaders/vehicle.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_ships SOURCE shaders/ships.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_baygrass SOURCE shaders/baygrass.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment
            surface_shadow_vs:vertex)
quench_add_shaders(cruiser NAME demo_bayshade SOURCE shaders/bayshade.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment)
quench_add_shaders(cruiser NAME demo_cay SOURCE shaders/cay.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_inlay SOURCE shaders/inlay.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_bridge SOURCE shaders/bridge.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_sailcloth SOURCE shaders/sailcloth.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_hull SOURCE shaders/hull.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_airframe SOURCE shaders/airframe.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_bulkhead SOURCE shaders/bulkhead.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_sand SOURCE shaders/sand.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_gbuffer_fs:fragment surface_local_shadows_fs:fragment)

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND NOT CMAKE_CROSSCOMPILING)
    include(studio/Studio.cmake)
endif()
if((CMAKE_SYSTEM_NAME STREQUAL "Darwin" OR WIN32) AND NOT CMAKE_CROSSCOMPILING)
    include(editor/Editor.cmake)
endif()

if(NOT CMAKE_CROSSCOMPILING AND NOT CRUISER_ISLES)
    enable_testing()
    if(TARGET island_map_tests)
        add_test(NAME island_map COMMAND island_map_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    endif()
    add_test(NAME model_integrity COMMAND cruiser_pack_models
        "${raw_dir}" "${bundle_dir}" "${model_index}" "${profile}" "${finish_dir}" --verify)
    add_test(NAME model_staging COMMAND ${CMAKE_COMMAND} -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/StageTests.cmake")
    add_executable(sail_rig_tests tests/SailRigTests.cpp)
    target_include_directories(sail_rig_tests PRIVATE src/sections)
    target_link_libraries(sail_rig_tests PRIVATE quench_assets quench_glm)
    add_dependencies(sail_rig_tests cruiser_shared)
    add_test(NAME sail_rig_clearance COMMAND sail_rig_tests "${bundle_dir}/vessels")
    add_executable(cockpit_water_tests tests/CockpitWaterTests.cpp src/sections/HarbourBoat.cpp)
    target_include_directories(cockpit_water_tests PRIVATE src/sections)
    target_link_libraries(cockpit_water_tests PRIVATE quench_render quench_physics)
    add_dependencies(cockpit_water_tests cruiser_shared)
    add_test(NAME cockpit_clearance COMMAND cockpit_water_tests "${bundle_dir}/vessels")
    add_executable(drive_wash_tests tests/DriveWashTests.cpp)
    target_include_directories(drive_wash_tests PRIVATE src/sections)
    target_link_libraries(drive_wash_tests PRIVATE quench_render quench_physics)
    add_dependencies(drive_wash_tests cruiser_shared)
    add_test(NAME drive_wash COMMAND drive_wash_tests "${bundle_dir}/vessels")
    add_executable(engine_revs_tests tests/EngineRevsTests.cpp)
    target_include_directories(engine_revs_tests PRIVATE src/sections)
    target_link_libraries(engine_revs_tests PRIVATE quench_glm)
    add_test(NAME engine_revs COMMAND engine_revs_tests)
    add_executable(roof_panel_tests tests/RoofPanelTests.cpp)
    target_include_directories(roof_panel_tests PRIVATE src/sections)
    target_link_libraries(roof_panel_tests PRIVATE quench_audio quench_glm)
    add_test(NAME roof_panel COMMAND roof_panel_tests)
    add_executable(bimini_top_tests tests/BiminiTopTests.cpp)
    target_include_directories(bimini_top_tests PRIVATE src/sections)
    target_link_libraries(bimini_top_tests PRIVATE quench_audio quench_glm)
    add_test(NAME bimini_top COMMAND bimini_top_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(screen_gate_tests tests/ScreenGateTests.cpp)
    target_include_directories(screen_gate_tests PRIVATE src/sections)
    target_link_libraries(screen_gate_tests PRIVATE quench_audio quench_glm)
    add_test(NAME screen_gate COMMAND screen_gate_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(lanyard_tests tests/LanyardTests.cpp)
    target_include_directories(lanyard_tests PRIVATE src/sections)
    target_link_libraries(lanyard_tests PRIVATE quench_glm)
    add_test(NAME lanyard COMMAND lanyard_tests)
    add_executable(rib_tests tests/RibTests.cpp)
    target_include_directories(rib_tests PRIVATE src/sections)
    target_link_libraries(rib_tests PRIVATE quench_audio quench_glm)
    add_test(NAME rib COMMAND rib_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(whip_tests tests/WhipTests.cpp)
    target_include_directories(whip_tests PRIVATE src/sections)
    target_link_libraries(whip_tests PRIVATE quench_glm)
    add_test(NAME whips COMMAND whip_tests)
    add_executable(outboard_tilt_tests tests/OutboardTiltTests.cpp)
    target_include_directories(outboard_tilt_tests PRIVATE src/sections)
    target_link_libraries(outboard_tilt_tests PRIVATE quench_glm)
    add_test(NAME outboard_tilt COMMAND outboard_tilt_tests)
    add_executable(hull_water_sound_tests tests/HullWaterSoundTests.cpp)
    target_include_directories(hull_water_sound_tests PRIVATE src/sections)
    target_link_libraries(hull_water_sound_tests PRIVATE quench_audio quench_glm)
    add_test(NAME hull_water_sound COMMAND hull_water_sound_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(wave_contact_tests tests/WaveContactTests.cpp)
    target_include_directories(wave_contact_tests PRIVATE src/sections)
    target_link_libraries(wave_contact_tests PRIVATE quench_glm)
    add_test(NAME wave_contact COMMAND wave_contact_tests)
    add_executable(planing_trim_tests tests/PlaningTrimTests.cpp)
    target_include_directories(planing_trim_tests PRIVATE src/sections)
    add_test(NAME planing_trim COMMAND planing_trim_tests)
    add_executable(pilot_drive_tests tests/PilotDriveTests.cpp)
    target_include_directories(pilot_drive_tests PRIVATE src/sections)
    target_link_libraries(pilot_drive_tests PRIVATE quench_physics quench_glm)
    add_test(NAME pilot_drive COMMAND pilot_drive_tests)
    add_executable(pilot_trial_tests tests/PilotTrialTests.cpp)
    target_include_directories(pilot_trial_tests PRIVATE src/sections)
    target_link_libraries(pilot_trial_tests PRIVATE quench_render quench_physics)
    add_test(NAME pilot_trial COMMAND pilot_trial_tests)
    add_executable(running_trim_tests tests/RunningTrimTests.cpp)
    target_include_directories(running_trim_tests PRIVATE src/sections)
    target_link_libraries(running_trim_tests PRIVATE quench_render quench_physics)
    add_test(NAME running_trim COMMAND running_trim_tests)
    add_executable(hull_wind_tests tests/HullWindTests.cpp)
    target_include_directories(hull_wind_tests PRIVATE src/sections)
    target_link_libraries(hull_wind_tests PRIVATE quench_render quench_physics)
    add_test(NAME hull_wind COMMAND hull_wind_tests)
    add_test(NAME hull_wind_anchor COMMAND hull_wind_tests anchor)
    add_test(NAME hull_wind_left COMMAND hull_wind_tests left)
    add_executable(bowrider_sound_tests tests/BowriderSoundTests.cpp)
    target_include_directories(bowrider_sound_tests PRIVATE src/sections)
    target_link_libraries(bowrider_sound_tests PRIVATE quench_audio quench_glm)
    add_test(NAME bowrider_sound COMMAND bowrider_sound_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(outboard_sound_tests tests/OutboardSoundTests.cpp)
    target_include_directories(outboard_sound_tests PRIVATE src/sections)
    target_link_libraries(outboard_sound_tests PRIVATE quench_audio quench_glm)
    add_test(NAME outboard_sound COMMAND outboard_sound_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(boat_water_tests tests/BoatWaterTests.cpp)
    target_include_directories(boat_water_tests PRIVATE src/sections)
    target_link_libraries(boat_water_tests PRIVATE quench_render quench_glm)
    add_test(NAME boat_water COMMAND boat_water_tests "${CMAKE_CURRENT_SOURCE_DIR}/shaders/WaveLight.hlsli")
    add_executable(wet_pane_tests tests/WetPaneTests.cpp)
    target_include_directories(wet_pane_tests PRIVATE src/sections)
    target_link_libraries(wet_pane_tests PRIVATE quench_assets quench_glm)
    add_dependencies(wet_pane_tests cruiser_shared)
    add_test(NAME wet_pane COMMAND wet_pane_tests "${bundle_dir}/vessels"
             "${CMAKE_CURRENT_SOURCE_DIR}/assets_src/vessels/pilot-boat-wipers.json")
    add_executable(express_screen_tests tests/ExpressScreenTests.cpp)
    target_include_directories(express_screen_tests PRIVATE src/sections src)
    target_link_libraries(express_screen_tests PRIVATE quench_assets quench_glm)
    add_dependencies(express_screen_tests cruiser_shared)
    add_test(NAME express_screen COMMAND express_screen_tests "${bundle_dir}/vessels")
    add_executable(open_screen_tests tests/OpenScreenTests.cpp)
    target_include_directories(open_screen_tests PRIVATE src/sections src)
    target_link_libraries(open_screen_tests PRIVATE quench_assets quench_glm)
    add_dependencies(open_screen_tests cruiser_shared)
    add_test(NAME open_screen COMMAND open_screen_tests "${bundle_dir}/vessels")
    set(site_ground src/sections/SitePlan.cpp src/sections/SiteGround.cpp)
    add_executable(port_site_tests tests/PortSiteTests.cpp src/sections/GreatBay.cpp ${site_ground} src/sections/BayWoods.cpp src/sections/ShipPlan.cpp)
    target_include_directories(port_site_tests PRIVATE src/sections src)
    target_compile_definitions(port_site_tests PRIVATE ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets_src" PORT="${CRUISER_PORT}/port" SHIPS="${CRUISER_SHIPS}/ships")
    target_link_libraries(port_site_tests PRIVATE quench_render quench_physics quench_animation)
    if(EXISTS "${CRUISER_PORT}/port/port.txt")
        add_test(NAME port_site COMMAND port_site_tests)
    endif()
    add_executable(port_night_tests tests/PortNightTests.cpp src/sections/PortNight.cpp)
    target_include_directories(port_night_tests PRIVATE src/sections)
    target_compile_definitions(port_night_tests PRIVATE PORT="${CRUISER_PORT}/port")
    target_link_libraries(port_night_tests PRIVATE quench_render)
    add_test(NAME port_night COMMAND port_night_tests)
    add_executable(ship_tests tests/ShipTests.cpp src/sections/ShipPlan.cpp src/sections/SitePlan.cpp)
    target_include_directories(ship_tests PRIVATE src/sections src)
    target_compile_definitions(ship_tests PRIVATE ASSETS="${CRUISER_SHIPS}")
    target_link_libraries(ship_tests PRIVATE quench_render quench_physics)
    add_test(NAME ships COMMAND ship_tests)
    add_executable(bay_shelter_tests tests/BayShelterTests.cpp src/sections/BayShelter.cpp src/sections/GreatBay.cpp ${site_ground} src/sections/BayWoods.cpp)
    target_include_directories(bay_shelter_tests PRIVATE src/sections src)
    target_compile_definitions(bay_shelter_tests PRIVATE ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets_src" PLACES="${CRUISER_PORT}")
    target_link_libraries(bay_shelter_tests PRIVATE quench_render quench_physics quench_animation)
    add_test(NAME bay_shelter COMMAND bay_shelter_tests)
    if(place_models)
        add_executable(bay_surf_tests tests/BaySurfTests.cpp src/sections/BaySurf.cpp src/sections/BaySolids.cpp src/sections/BayShelter.cpp
            src/sections/GreatBay.cpp ${site_ground} src/sections/BayWoods.cpp)
        target_include_directories(bay_surf_tests PRIVATE src/sections src)
        target_compile_definitions(bay_surf_tests PRIVATE ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets_src" PLACES="${CRUISER_PORT}"
            MODELS="${raw_dir}")
        target_link_libraries(bay_surf_tests PRIVATE quench_render quench_physics quench_animation)
        add_dependencies(bay_surf_tests cruiser_leaves ${port_target})
        add_test(NAME bay_surf COMMAND bay_surf_tests)
    endif()
    add_executable(gull_flock_tests tests/GullFlockTests.cpp src/sections/GullFlock.cpp src/sections/GullCoast.cpp)
    target_include_directories(gull_flock_tests PRIVATE src/sections)
    target_link_libraries(gull_flock_tests PRIVATE quench_glm)
    add_test(NAME gull_flock COMMAND gull_flock_tests)
    add_executable(gull_habitat_tests tests/GullHabitatTests.cpp src/sections/GullFlock.cpp
        src/sections/GreatBay.cpp ${site_ground} src/sections/BayHabitat.cpp src/sections/BayWoods.cpp)
    target_include_directories(gull_habitat_tests PRIVATE src/sections src)
    target_compile_definitions(gull_habitat_tests PRIVATE ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets_src"
        PERCHES="${perch_dir}/strand/perches.bin")
    target_link_libraries(gull_habitat_tests PRIVATE quench_render quench_physics quench_animation)
    add_dependencies(gull_habitat_tests cruiser_perches)
    add_test(NAME gull_habitat COMMAND gull_habitat_tests)
    # A count to compare before and after a change of where the gulls live. Not a test.
    add_executable(gull_meetings EXCLUDE_FROM_ALL tests/GullMeetings.cpp src/sections/GullFlock.cpp
        src/sections/GullCoast.cpp src/sections/GreatBay.cpp ${site_ground} src/sections/BayHabitat.cpp src/sections/BayWoods.cpp)
    target_include_directories(gull_meetings PRIVATE src/sections src)
    target_compile_definitions(gull_meetings PRIVATE ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets_src"
        PERCHES="${perch_dir}/strand/perches.bin")
    add_dependencies(gull_meetings cruiser_perches)
    target_link_libraries(gull_meetings PRIVATE quench_render quench_physics quench_animation)
    add_executable(gull_stones_tests tests/GullStonesTests.cpp src/sections/GullFlock.cpp
        src/sections/GreatBay.cpp ${site_ground} src/sections/BayHabitat.cpp src/sections/BayWoods.cpp)
    target_include_directories(gull_stones_tests PRIVATE src/sections src)
    target_compile_definitions(gull_stones_tests PRIVATE ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets_src"
        PERCHES="${perch_dir}/strand/perches.bin" STONES="${raw_dir}/vegetation/highland.qmodel")
    target_link_libraries(gull_stones_tests PRIVATE quench_render quench_physics quench_animation)
    add_dependencies(gull_stones_tests cruiser_perches cruiser_leaves)
    add_test(NAME gull_stones COMMAND gull_stones_tests)
    add_executable(gull_sound_tests tests/GullSoundTests.cpp)
    target_include_directories(gull_sound_tests PRIVATE src/sections)
    target_link_libraries(gull_sound_tests PRIVATE quench_audio quench_glm)
    add_test(NAME gull_sound COMMAND gull_sound_tests)
    add_executable(cay_glass_tests tests/CayGlassTests.cpp)
    target_include_directories(cay_glass_tests PRIVATE src/sections src)
    target_link_libraries(cay_glass_tests PRIVATE quench_assets quench_glm)
    add_dependencies(cay_glass_tests cruiser_shared)
    add_test(NAME cay_glass COMMAND cay_glass_tests "${bundle_dir}/aircraft")
    add_executable(bay_showers_tests tests/BayShowersTests.cpp)
    target_include_directories(bay_showers_tests PRIVATE src/sections)
    target_link_libraries(bay_showers_tests PRIVATE quench_weather quench_glm)
    add_test(NAME bay_showers COMMAND bay_showers_tests)
    add_executable(summit_tests tests/SummitTests.cpp)
    target_include_directories(summit_tests PRIVATE src/sections)
    target_link_libraries(summit_tests PRIVATE quench_render quench_glm)
    add_dependencies(summit_tests cruiser_shared)
    add_test(NAME summit_stations COMMAND summit_tests "${bundle_dir}/strand")
    add_executable(anchor_gear_tests tests/AnchorGearTests.cpp)
    target_include_directories(anchor_gear_tests PRIVATE src/sections)
    target_link_libraries(anchor_gear_tests PRIVATE quench_glm)
    add_test(NAME anchor_gear COMMAND anchor_gear_tests)

    add_executable(marine_horn_tests tests/MarineHornTests.cpp)
    target_include_directories(marine_horn_tests PRIVATE src/sections)
    target_link_libraries(marine_horn_tests PRIVATE quench_audio quench_glm)
    add_test(NAME marine_horn COMMAND marine_horn_tests)
    add_executable(surf_sound_tests tests/SurfSoundTests.cpp src/sections/SurfSound.cpp src/sections/SurfSand.cpp)
    target_include_directories(surf_sound_tests PRIVATE src/sections src)
    target_link_libraries(surf_sound_tests PRIVATE quench_render quench_audio)
    add_test(NAME surf_sound COMMAND surf_sound_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(wiper_sound_tests tests/WiperSoundTests.cpp)
    target_include_directories(wiper_sound_tests PRIVATE src/sections)
    target_link_libraries(wiper_sound_tests PRIVATE quench_audio quench_glm)
    add_test(NAME wiper_sound COMMAND wiper_sound_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(windlass_sound_tests tests/WindlassSoundTests.cpp)
    target_include_directories(windlass_sound_tests PRIVATE src/sections)
    target_link_libraries(windlass_sound_tests PRIVATE quench_audio quench_glm)
    add_test(NAME windlass_sound COMMAND windlass_sound_tests "${CMAKE_CURRENT_SOURCE_DIR}/assets_src")
    add_executable(boat_lamps_tests tests/BoatLampsTests.cpp)
    target_include_directories(boat_lamps_tests PRIVATE src/sections)
    target_link_libraries(boat_lamps_tests PRIVATE quench_glm)
    add_test(NAME boat_lamps COMMAND boat_lamps_tests)
    add_executable(last_light_tests tests/LastLightTests.cpp)
    target_include_directories(last_light_tests PRIVATE src/sections)
    target_link_libraries(last_light_tests PRIVATE quench_glm)
    add_test(NAME last_light_rules COMMAND last_light_tests)
    add_executable(sounding_grid_tests tests/SoundingGridTests.cpp)
    target_include_directories(sounding_grid_tests PRIVATE src/sections)
    target_link_libraries(sounding_grid_tests PRIVATE quench_glm)
    add_test(NAME sounding_grid COMMAND sounding_grid_tests)
    add_executable(berth_tests tests/BerthTests.cpp)
    target_include_directories(berth_tests PRIVATE src/sections)
    target_link_libraries(berth_tests PRIVATE quench_glm)
    add_test(NAME berth_clearance COMMAND berth_tests)
    add_executable(shore_shadow_tests tests/ShoreShadowTests.cpp)
    target_include_directories(shore_shadow_tests PRIVATE src/sections)
    target_link_libraries(shore_shadow_tests PRIVATE quench_glm)
    add_test(NAME shore_shadow_bounds COMMAND shore_shadow_tests)
    add_executable(strand_height_tests tests/StrandHeightTests.cpp)
    target_include_directories(strand_height_tests PRIVATE src)
    target_link_libraries(strand_height_tests PRIVATE quench_render quench_app)
    add_test(NAME strand_heights COMMAND strand_height_tests)
    add_executable(strategy_boat_tests tests/StrategyBoatTests.cpp)
    target_include_directories(strategy_boat_tests PRIVATE src/sections)
    target_link_libraries(strategy_boat_tests PRIVATE quench_glm)
    add_test(NAME strategy_boat COMMAND strategy_boat_tests)
    add_executable(lifeline_tests tests/LifelineTests.cpp)
    target_include_directories(lifeline_tests PRIVATE src/sections)
    target_link_libraries(lifeline_tests PRIVATE quench_glm)
    add_test(NAME lifeline COMMAND lifeline_tests)
    add_executable(strategy_flight_tests tests/StrategyFlightTests.cpp)
    target_include_directories(strategy_flight_tests PRIVATE src/sections)
    target_link_libraries(strategy_flight_tests PRIVATE quench_glm)
    add_test(NAME strategy_flight_physics COMMAND strategy_flight_tests)
    add_test(NAME strategy_flight COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_flight.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_flight)
    set_tests_properties(strategy_flight PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_fly COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_fly.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_fly)
    set_tests_properties(strategy_fly PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_fly_touch COMMAND cruiser --mobile --strategy --window 844x390 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_fly_touch.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_fly_touch)
    set_tests_properties(strategy_fly_touch PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    foreach(touch last_light_chart_touch last_light_touch last_light_survey_touch water_helm_touch water_roof_touch
            water_bimini_touch water_gate_touch water_jet_gate_touch water_tilt_touch water_ignition_touch water_engine_menu_touch
            water_squall_touch water_angler_touch water_express_touch water_pilot_touch)
        add_test(NAME ${touch} COMMAND cruiser --mobile --window 844x390 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${touch}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${touch})
        set_tests_properties(${touch} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    # The main menu, which scripted runs skip without --menu.
    set(menu_tests menu menu_return menu_quit menu_pool menu_transition menu_touch menu_touch_landscape menu_settings menu_hdr menu_boats
                   menu_customize menu_conditions menu_lee menu_pilot isles_pilot isles_pilot_rain
                   menu_archipelago menu_map menu_layers menu_mouse_frame menu_audio)
    foreach(menu IN LISTS menu_tests)
        set(menu_window --window 960x540)
        if(menu STREQUAL "menu_touch")
            set(menu_window --mobile --window 390x844)
        elseif(menu STREQUAL "menu_pilot")
            set(menu_window --window 1280x720)
        elseif(menu STREQUAL "menu_touch_landscape")
            set(menu_window --mobile --window 956x440)
        elseif(menu STREQUAL "menu_hdr")
            list(APPEND menu_window --hdr-headroom 4)
        endif()
        add_test(NAME ${menu} COMMAND cruiser --menu ${menu_window} --offscreen --no-audio
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${menu}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${menu})
        set_tests_properties(${menu} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME strategy COMMAND cruiser --strategy --frame-size 960x540 --offscreen
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy)
    set_tests_properties(strategy PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_islands COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_islands.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_islands)
    set_tests_properties(strategy_islands PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_fleet COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_fleet.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_fleet)
    set_tests_properties(strategy_fleet PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_effects COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_effects.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_effects)
    set_tests_properties(strategy_effects PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    foreach(view strategy_route strategy_lifeline strategy_rendezvous strategy_traffic)
        add_test(NAME ${view} COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${view}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${view})
        set_tests_properties(${view} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    foreach(view strategy_lifeline_touch strategy_flight_hud)
        add_test(NAME ${view} COMMAND cruiser --mobile --strategy --window 844x390 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${view}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${view})
        set_tests_properties(${view} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    # Keep narrow screens covered as the touch controls and the instrument cluster evolve.
    foreach(view water_hud water_engine_menu_touch isles_yard_touch last_light_touch strategy_lifeline_touch strategy_flight_hud)
        set(portrait_mode)
        if(view MATCHES "^strategy_")
            set(portrait_mode --strategy)
        elseif(view MATCHES "^isles_")
            set(portrait_mode --isles)
        endif()
        add_test(NAME ${view}_portrait COMMAND cruiser --mobile ${portrait_mode} --window 390x844 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${view}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${view}_portrait)
        set_tests_properties(${view}_portrait PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME strategy_map COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_map.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_map)
    set_tests_properties(strategy_map PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    foreach(view strategy_audio water_audio water_wave_sound water_running_sound water_bowrider_sound
                 water_bank_sound water_pilot_sound water_pilot_diesel cay172_ignition)
        set(audio_mode)
        if(view STREQUAL "strategy_audio")
            set(audio_mode --strategy-km 16)
        endif()
        add_test(NAME ${view} COMMAND cruiser ${audio_mode} --window 960x540 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${view}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${view})
        set_tests_properties(${view} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    foreach(view strategy_roof strategy_strand strategy_cay_lod)
        add_test(NAME ${view} COMMAND cruiser --strategy-km 16 --window 1280x720 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${view}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${view})
        set_tests_properties(${view} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    add_test(NAME strategy_groves COMMAND cruiser --strategy-km 16 --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_groves.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_groves)
    set_tests_properties(strategy_groves PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_weather COMMAND cruiser --strategy-km 16 --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_weather.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_weather)
    set_tests_properties(strategy_weather PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_stream COMMAND cruiser --strategy-km 16 --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_stream.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_stream)
    set_tests_properties(strategy_stream PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_crossing COMMAND cruiser --strategy-km 16 --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_crossing.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_crossing)
    set_tests_properties(strategy_crossing PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME strategy_drive COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_drive.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_drive)
    set_tests_properties(strategy_drive PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    file(STRINGS "${quench_SOURCE_DIR}/include/quench/water/Water.h" current_api REGEX "struct WaterCurrent")
    if(current_api)
        foreach(hud water_hud_navigation water_hud_labels water_hud_touch water_hud_touch_portrait water_mouse_frame water_horn)
            set(hud_window --window 1440x810)
            set(hud_script ${hud})
            if(hud MATCHES "touch")
                set(hud_script water_hud_touch)
                if(hud MATCHES "portrait")
                    set(hud_window --mobile --window 390x844)
                else()
                    set(hud_window --mobile --window 844x390)
                endif()
            endif()
            add_test(NAME ${hud} COMMAND cruiser --helm ${hud_window} --offscreen --no-settings
                --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${hud_script}.txt
                --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${hud})
            set_tests_properties(${hud} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        endforeach()
        foreach(pause water_pause water_pause_touch water_pause_touch_portrait)
            set(pause_window --window 1280x720)
            set(pause_script water_pause)
            if(pause MATCHES "touch")
                set(pause_script water_pause_touch)
                if(pause MATCHES "portrait")
                    set(pause_window --mobile --window 390x844)
                else()
                    set(pause_window --mobile --window 844x390)
                endif()
            endif()
            add_test(NAME ${pause} COMMAND cruiser ${pause_window} --offscreen --no-settings
                --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${pause_script}.txt
                --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${pause})
            set_tests_properties(${pause} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        endforeach()
        add_test(NAME water_current COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_current.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_current)
        set_tests_properties(water_current PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endif()
    add_executable(fastback_tests tests/FastbackTests.cpp src/sections/Fastback.cpp)
    target_include_directories(fastback_tests PRIVATE src/sections)
    target_link_libraries(fastback_tests PRIVATE quench_physics quench_glm)
    add_test(NAME fastback_physics COMMAND fastback_tests)
    add_executable(cay_flight_tests tests/CayFlightTests.cpp)
    target_include_directories(cay_flight_tests PRIVATE src/sections)
    target_link_libraries(cay_flight_tests PRIVATE quench_glm)
    add_test(NAME cay_flight_physics COMMAND cay_flight_tests)

    add_executable(cay_rig_tests tests/CayRigTests.cpp)
    target_include_directories(cay_rig_tests PRIVATE src/sections)
    target_link_libraries(cay_rig_tests PRIVATE quench_render quench_physics)
    add_dependencies(cay_rig_tests cruiser_shared)
    add_test(NAME cay_float_rig COMMAND cay_rig_tests "${bundle_dir}/aircraft")
    file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/SceneAssets.h" house_lod_api REGEX "bool requestLod")
    if(cluster_lod_api)
        add_test(NAME strategy_horizon COMMAND cruiser --strategy-km 16 --window 1280x720 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_horizon.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_horizon)
        set_tests_properties(strategy_horizon PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        add_test(NAME water_cluster_lod COMMAND cruiser --frame-size 960x540 --offscreen --no-settings --cluster-lod
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_cluster_lod.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_cluster_lod)
        add_test(NAME water_cluster_stream COMMAND cruiser --frame-size 960x540 --offscreen --no-settings --cluster-stream
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_cluster_stream.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_cluster_stream)
        file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/Renderer.h" cluster_memory_api REGEX "bool clusterVisibilityBuffer")
        if(page_api)
            add_test(NAME water_cluster_pages COMMAND cruiser --frame-size 960x540 --offscreen --no-settings --no-audio
                --cluster-pages --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_cluster_pages.txt
                --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_cluster_pages)
            set_tests_properties(water_cluster_pages PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        endif()
        if(feedback_api AND cluster_memory_api)
            add_test(NAME water_cluster_feedback COMMAND cruiser --frame-size 960x540 --offscreen --no-settings --no-audio
                --cluster-pages --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_cluster_feedback.txt
                --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_cluster_feedback)
            set_tests_properties(water_cluster_feedback PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        endif()
        if(branch_api)
            add_test(NAME water_cluster_branches COMMAND cruiser --frame-size 960x540 --offscreen --no-settings --no-audio
                --cluster-pages --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_cluster_branches.txt
                --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_cluster_branches)
            set_tests_properties(water_cluster_branches PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        endif()
        if(cluster_memory_api)
            add_test(NAME water_cluster_memory COMMAND cruiser --frame-size 960x540 --offscreen --no-settings --cluster-lod
                --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_cluster_memory.txt
                --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_cluster_memory)
            set_tests_properties(water_cluster_memory PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        endif()
        set_tests_properties(water_cluster_lod water_cluster_stream PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endif()
    set(house_tests water_saltbay)
    if(house_lod_api)
        list(APPEND house_tests water_house_lod water_house_transfer)
    endif()
    file(STRINGS "${quench_SOURCE_DIR}/include/quench/render/SceneAssets.h" texture_size_api REGEX "changeTextureSkipLevels")
    if(texture_size_api)
        list(APPEND house_tests water_textures)
    endif()
    add_test(NAME water_angler COMMAND cruiser --angler --frame-size 960x540 --offscreen --no-settings --no-audio
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_angler.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_angler)
    set_tests_properties(water_angler PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    add_test(NAME isles_gull_watch COMMAND cruiser --yard --frame-size 960x540 --offscreen --no-settings --no-audio
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/isles_gull_watch.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/isles_gull_watch)
    add_test(NAME isles_gull_watch_mobile COMMAND cruiser --yard --mobile --window 844x390 --offscreen --no-settings --no-audio
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/isles_gull_watch.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/isles_gull_watch_mobile)
    add_test(NAME isles_gulls_mobile COMMAND cruiser --isles --mobile --window 844x390 --offscreen --no-settings --no-audio
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/isles_gulls.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/isles_gulls_mobile)
    set_tests_properties(isles_gull_watch isles_gull_watch_mobile isles_gulls_mobile
        PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    # Without berths for ships in the plan of the port they have nothing to look at.
    set(ship_views)
    if(EXISTS "${CRUISER_PORT}/port/port.txt")
        file(STRINGS "${CRUISER_PORT}/port/port.txt" ship_berths LIMIT_COUNT 1 REGEX "^shipberth ")
        if(ship_berths)
            set(ship_views isles_port_ships isles_ship_contacts)
            if(EXISTS "${CRUISER_SHIPS}/ships/ship-liner-skylight-1-lod0.glb")
                list(APPEND ship_views isles_liner_decks)
            endif()
        endif()
    endif()
    # The way in between the moles of the yard is there only with their plan.
    if(EXISTS "${CRUISER_PORT}/harbour/harbour.txt")
        set(harbour_views isles_lee isles_surf)
    endif()
    foreach(view isles_squall isles_slam isles_glass_surge isles_glass_storm isles_free_flight isles_summits isles_traffic
                 isles_helm_chart isles_port isles_port_bed isles_port_night isles_port_horizon isles_port_contacts
                 isles_port_mooring isles_port_chart ${ship_views}
                 isles_yard isles_yard_mooring isles_yard_contacts isles_yard_berths isles_yard_touch
                 isles_yard_works isles_yard_horizon isles_yard_chart isles_yard_hall isles_yard_fuel
                 isles_daybreak isles_yard_shadows isles_yard_apron isles_yard_bed isles_water_map isles_clouds isles_showers isles_cay_rain
                 isles_yard_rain isles_wood_motion isles_gulls isles_gull_weather isles_left_at_anchor ${harbour_views})
        set(yard_window --frame-size 960x540)
        if(view STREQUAL isles_yard_touch)
            set(yard_window --mobile --window 844x390)
        elseif(view STREQUAL isles_yard_horizon OR view STREQUAL isles_yard_rain OR view STREQUAL isles_wood_motion)
            set(yard_window --frame-size 1440x810)
        endif()
        add_test(NAME ${view} COMMAND cruiser --isles ${yard_window} --offscreen --no-settings --no-audio
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${view}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${view})
        set_tests_properties(${view} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    if(harbour_views)
        add_test(NAME isles_surf_sound COMMAND cruiser --isles --frame-size 480x270 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/isles_surf_sound.txt
            --audio-capture ${CMAKE_CURRENT_BINARY_DIR}/checks/isles_surf_sound.wav
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/isles_surf_sound)
        set_tests_properties(isles_surf_sound PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endif()
    if(cluster_lod_api)
        add_test(NAME isles_port_clusters COMMAND cruiser --port --cluster-lod --frame-size 960x540 --offscreen --no-settings
            --no-audio --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/isles_port_clusters.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/isles_port_clusters)
        set_tests_properties(isles_port_clusters PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endif()
    add_test(NAME tern_spit COMMAND cruiser --section spit --frame-size 960x540 --offscreen --no-settings --no-audio
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/tern_spit.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/tern_spit)
    set_tests_properties(tern_spit PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    foreach(view water water_fleet water_outboard water_drives water_triple water_planing water_wash water_capsize water_craft
            water_materials water_hud water_controls water_pilot_views water_pilot_console water_pilot_rig water_pilot_surfaces
            water_pilot_equipment water_pilot_lamps
            water_transom water_shaftlines water_express
            water_instruments water_displays water_dials water_seats water_jet_helm water_jet_deck water_bridge water_stations water_bulkhead
            water_rig water_eelgrass water_turbo water_deflector water_slow_turn water_dry_prop water_astern water_heel water_roof
            water_heel_bowrider water_lamps_bowrider water_lamps water_drops water_glass_crosswind water_glass_lagoon
            water_glass_fleet
            water_bimini water_bimini_fleet water_gate water_gate_fleet water_gate_sound water_jet_gate water_jet_gate_sound
            water_lanyard
            water_tilt water_tilt_shallows water_tilt_bowrider water_tilt_fleet water_tilt_sound water_raised_throttle water_raised_idle
            water_ignition water_idle water_trim water_engine_menu water_anchor water_wind water_anchor_sound water_squall water_wipers water_angler_wiper water_express_wiper water_pilot_wiper water_open_screens water_hatch_sound water_wiper_sound
            last_light last_light_chart last_light_signal last_light_blackout last_light_survey last_light_pad
            water_gamepad water_trees water_groves water_distance water_coral_garden
                 ${house_tests} water_simulation_lod water_render_scale water_shadow_range water_ray_toggle
                 water_indirect water_mirror_toggle water_flight water_cabin water_aerobatics water_skim water_fastback water_aerial)
        add_test(NAME ${view} COMMAND cruiser --frame-size 960x540 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/${view}.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/${view})
        set_tests_properties(${view} PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endforeach()
    if(EXISTS "${quench_SOURCE_DIR}/include/quench/render/MeshStream.h")
        add_test(NAME water_tree_stream COMMAND cruiser --mobile --frame-size 1440x664 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_tree_stream.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_tree_stream)
        set_tests_properties(water_tree_stream PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endif()
    if(EXISTS "${quench_SOURCE_DIR}/shaders/quench/SurfaceDeform.hlsli")
        add_test(NAME water_motion_shadows COMMAND cruiser --frame-size 960x540 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_motion_shadows.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_motion_shadows)
        set_tests_properties(water_motion_shadows PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
        add_test(NAME water_mobile_trees COMMAND cruiser --mobile --frame-size 1440x664 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_mobile_trees.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_mobile_trees)
        set_tests_properties(water_mobile_trees PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endif()
endif()
