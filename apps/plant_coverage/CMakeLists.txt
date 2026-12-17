# plant_coverage: how much of each land the mods' plants cover, by the plants' own rules (Coverage.h). The core is a
# library of its own, which the tests link too
add_library(plant_coverage_core STATIC Coverage.cpp Coverage.h)
target_link_libraries(plant_coverage_core PUBLIC openblack_lib lnd)
target_include_directories(plant_coverage_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
set_property(TARGET plant_coverage_core PROPERTY FOLDER "tools")

add_executable(plant_coverage plant_coverage.cpp)
target_link_libraries(plant_coverage PRIVATE plant_coverage_core ModLoader)
set_property(TARGET plant_coverage PROPERTY FOLDER "tools")
