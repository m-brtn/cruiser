# The studio uses the game's current scene, shaders, feature switches and staged
# assets. It has its own entry in the build graph and never ships in the game.
get_target_property(studio_sources cruiser SOURCES)
add_executable(cruiser_studio EXCLUDE_FROM_ALL ${studio_sources})
foreach(prop IN ITEMS COMPILE_DEFINITIONS INCLUDE_DIRECTORIES COMPILE_OPTIONS LINK_LIBRARIES LINK_OPTIONS)
    get_target_property(value cruiser ${prop})
    if(value)
        set_property(TARGET cruiser_studio PROPERTY ${prop} "${value}")
    endif()
endforeach()
target_include_directories(cruiser_studio PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src")
target_compile_definitions(cruiser_studio PRIVATE CRUISER_STUDIO=1)
add_dependencies(cruiser_studio cruiser)

# Use the capture writer from the same Quench revision as the game. Only this
# executable supplies the extra output path. Quench's static library stays intact.
target_sources(cruiser_studio PRIVATE studio/src/Frames.cpp)
target_include_directories(cruiser_studio PRIVATE "${quench_SOURCE_DIR}/src/app")
