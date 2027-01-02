# The map editor of the great bay: a program of its own beside the game. It uses the game's modules for the ground, the
# plants and the sea with the game's compiled shaders and staged assets, and adds nothing to the game.
set(editor_map editor/src/IslandMap.cpp editor/src/Ground.cpp editor/src/Wild.cpp editor/src/Plants.cpp editor/src/Relief.cpp editor/src/Folder.cpp
    src/sections/GreatBay.cpp src/sections/SitePlan.cpp src/sections/SiteGround.cpp src/sections/BayWoods.cpp src/sections/GullFlock.cpp)

add_executable(cruiser_editor ${editor_map} editor/src/Editor.cpp editor/src/Stage.cpp editor/src/Pictures.cpp
    src/sections/BayShelter.cpp src/sections/BayStands.cpp src/sections/BayBodies.cpp src/sections/BaySolids.cpp src/sections/BaySurf.cpp src/sections/BayGrass.cpp src/sections/SaltwindYard.cpp src/sections/Site.cpp src/sections/Port.cpp src/sections/PortNight.cpp src/Geometry.cpp)
target_include_directories(cruiser_editor PRIVATE editor/src src)
target_compile_definitions(cruiser_editor PRIVATE EDITOR_PROJECT_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cruiser_editor PRIVATE quench_main quench_render quench_physics quench_animation quench_ui)
# The game's build compiles these shaders. The same names a second time would write over its files.
get_target_property(game_sources cruiser SOURCES)
foreach(shader IN ITEMS bay baywood bayshade baygrass canopy plants yard sand port vehicle)
    set(compiled ${game_sources})
    list(FILTER compiled INCLUDE REGEX "/quench_shaders/demo_${shader}/.*\\.cpp$")
    if(NOT compiled)
        message(FATAL_ERROR "The map editor finds no compiled shader demo_${shader}")
    endif()
    target_sources(cruiser_editor PRIVATE ${compiled})
    target_include_directories(cruiser_editor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/quench_shaders/demo_${shader}")
endforeach()
add_dependencies(cruiser_editor cruiser)
# Map Editor in the main menu of the game starts the program beside it.
set_property(SOURCE src/MainMenu.cpp APPEND PROPERTY COMPILE_DEFINITIONS CRUISER_EDITOR="cruiser_editor${CMAKE_EXECUTABLE_SUFFIX}")

if(NOT CRUISER_ISLES)
    add_executable(island_map_tests editor/tests/IslandMapTests.cpp ${editor_map})
    target_include_directories(island_map_tests PRIVATE editor/src src)
    target_link_libraries(island_map_tests PRIVATE quench_render quench_physics quench_animation)
endif()
