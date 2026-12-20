cmake_minimum_required(VERSION 3.28)
# macOS 14 is the engine's minimum (its metallibs); the iOS presets set 26.0.
if(CMAKE_HOST_APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS" AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET 14.0 CACHE STRING "Minimum macOS version" FORCE)
endif()
project(Cruiser VERSION 0.31.0 LANGUAGES C CXX)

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
    GIT_TAG 6f25cac1740e0c241e40fac2918af819714e047d)
FetchContent_MakeAvailable(quench)

# The host-tools preset builds only the engine's shader compiler and asset cooker (for the iOS builds).
if(QUENCH_HEADLESS)
    return()
endif()

include(assets_src/vessels/models.cmake)
quench_cook_assets(cruiser_leaves SOURCE_DIR assets_src
    TEXTURES materials/rock_face_03_diff_4k.jpg
             materials/plaster_color.jpg materials/limestone_color.jpg
             materials/wood_color.jpg materials/foliage_color.jpg
             materials/cruiser_enamel_a.png materials/cruiser_teak_a.png materials/cruiser_vinyl_a.png
    DATA_TEXTURES materials/cruiser_stainless_mr.png materials/cruiser_vinyl_mr.png
                  materials/registrations.png
                  materials/rock_face_03_arm_2k.jpg materials/rock_face_03_nor_gl_4k.jpg
                  materials/plaster_mr.jpg materials/plaster_normal.jpg materials/limestone_mr.jpg materials/limestone_normal.jpg
                  materials/wood_mr.jpg materials/wood_normal.jpg
                  materials/foliage_normal.jpg
    MODELS ${cruiser_vessels} strand/strand-key-lod0.glb strand/strand-branch-lod0.glb
           strand/strand-grass-lod0.glb strand/strand-grass-lod1.glb
           strand/strand-grass-lod2.glb strand/strand-grass-lod3.glb
           strand/strand-daisies-lod0.glb strand/strand-daisies-lod1.glb
           strand/strand-daisies-lod2.glb strand/strand-daisies-lod3.glb
           strand/reef-cleft-lod0.glb strand/reef-cleft-lod1.glb strand/reef-cleft-lod2.glb strand/reef-cleft-lod3.glb
           strand/reef-scarp-lod0.glb strand/reef-scarp-lod1.glb strand/reef-scarp-lod2.glb strand/reef-scarp-lod3.glb
           strand/reef-spur-lod0.glb strand/reef-spur-lod1.glb strand/reef-spur-lod2.glb strand/reef-spur-lod3.glb
           saltmarsh/Saltmarsh.glb aircraft/Cay172Flight.glb aircraft/Cay172Flight-lod1.glb
           aircraft/Cay172Flight-lod2.glb aircraft/Cay172Flight-lod3.glb aircraft/Cay172-Shutter.glb
           vegetation/groves.glb vegetation/garden.glb
           vegetation/coastal-shrub-1-lod0.glb vegetation/coastal-shrub-1-lod3.glb
           vegetation/coastal-shrub-2-lod0.glb vegetation/coastal-shrub-2-lod3.glb
           vegetation/coastal-shrub-3-lod0.glb vegetation/coastal-shrub-3-lod3.glb
           vegetation/sea-oats-1-lod0.glb vegetation/sea-oats-2-lod0.glb vegetation/sea-oats-3-lod0.glb
           vegetation/sea-oats-1-lod3.glb vegetation/sea-oats-2-lod3.glb vegetation/sea-oats-3-lod3.glb
           vehicles/GTBody.glb vehicles/GTWheel.glb vehicles/GTCaliper.glb vehicles/GTBrake.glb vehicles/GTReverse.glb
    FILES vessels/CREDITS.md strand/placement.txt strand/CREDITS.md aircraft/CREDITS.md materials/CREDITS.md saltmarsh/House-Credits.md vegetation/CREDITS.md)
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


quench_add_game(cruiser
    NAME "Cruiser"
    BUNDLE_ID org.quench.demo.cruiser
    ICON icon/icon.png
    ASSETS assets
    ORIENTATIONS all
    COOKED_ASSETS cruiser_leaves cruiser_licences
    SOURCES src/Camera.cpp src/Checks.cpp src/Common.cpp src/Geometry.cpp src/Demo.cpp src/GraphicsPanel.cpp
            src/Modes.cpp src/Settings.cpp src/Ui.cpp src/sections/HarbourBoat.cpp src/sections/Fastback.cpp
            src/sections/FastbackModel.cpp src/sections/WaterSection.cpp src/sections/StrategyControls.cpp)
target_link_libraries(cruiser PRIVATE quench_render quench_physics quench_ui)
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
if(cluster_lod_api AND (NOT CMAKE_CROSSCOMPILING OR ios_page_baker))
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
        set(house_file "${CMAKE_CURRENT_BINARY_DIR}/quench_cooked/cruiser_leaves/saltmarsh/Saltmarsh.qmodel")
        add_custom_command(OUTPUT "${page_dir}/baked.stamp"
            COMMAND "${page_baker}" "${house_file}" "${page_dir}"
            COMMAND ${CMAKE_COMMAND} -E touch "${page_dir}/baked.stamp"
            DEPENDS "${page_baker}" cruiser_leaves "${house_file}"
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
quench_add_shaders(cruiser NAME demo_checker SOURCE shaders/checker.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)
quench_add_ray_hits(cruiser NAME demo_hits SURFACES shaders/checker.hlsl)
# Allow a local override pointing at a checkout before the visibility controls.
if(EXISTS "${quench_SOURCE_DIR}/shaders/quench/SurfaceDeform.hlsli")
    target_compile_definitions(cruiser PRIVATE CRUISER_VISIBILITY=1)
    set(cruiser_deform surface_deform_cs:compute)
endif()
quench_add_shaders(cruiser NAME demo_plants SOURCE shaders/plants.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_shadow_vs:vertex ${cruiser_deform})
quench_add_shaders(cruiser NAME demo_propwash SOURCE shaders/propwash.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_cayprop SOURCE shaders/cayprop.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)
quench_add_shaders(cruiser NAME demo_sand SOURCE shaders/sand.hlsl
    ENTRIES surface_vs:vertex surface_fs:fragment surface_basic_fs:fragment surface_local_shadows_fs:fragment)

if(NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_executable(strategy_boat_tests tests/StrategyBoatTests.cpp)
    target_include_directories(strategy_boat_tests PRIVATE src/sections)
    target_link_libraries(strategy_boat_tests PRIVATE quench_glm)
    add_test(NAME strategy_boat COMMAND strategy_boat_tests)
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
    add_test(NAME strategy_map COMMAND cruiser --strategy --window 960x540 --offscreen --no-settings
        --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/strategy_map.txt
        --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/strategy_map)
    set_tests_properties(strategy_map PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    foreach(view strategy_audio water_audio)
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
    set(house_tests water_saltmarsh)
    if(house_lod_api)
        list(APPEND house_tests water_house_lod)
    endif()
    foreach(view water water_fleet water_outboard water_drives water_planing water_capsize water_craft water_trees water_groves water_distance
                 ${house_tests} water_simulation_lod water_render_scale water_shadow_range water_ray_toggle
                 water_mirror_toggle water_flight water_aerobatics water_skim water_fastback water_aerial)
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
        add_test(NAME water_mobile_trees COMMAND cruiser --mobile --frame-size 1440x664 --offscreen --no-settings
            --script ${CMAKE_CURRENT_SOURCE_DIR}/scenarios/water_mobile_trees.txt
            --user-dir ${CMAKE_CURRENT_BINARY_DIR}/checks/water_mobile_trees)
        set_tests_properties(water_mobile_trees PROPERTIES FAIL_REGULAR_EXPRESSION "FAIL line" RUN_SERIAL TRUE)
    endif()
endif()
