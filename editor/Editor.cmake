# The map editor of the great bay: a program of its own beside the game. It uses the game's modules for the ground, the
# plants and the sea with the game's shaders and staged assets, and adds nothing to the game.
set(editor_map
    editor/src/IslandMap.cpp src/sections/GreatBay.cpp src/sections/BayWoods.cpp src/sections/GullFlock.cpp)

if(NOT CRUISER_ISLES)
    add_executable(island_map_tests editor/tests/IslandMapTests.cpp ${editor_map})
    target_include_directories(island_map_tests PRIVATE editor/src src)
    target_link_libraries(island_map_tests PRIVATE quench_render quench_physics quench_animation)
endif()
