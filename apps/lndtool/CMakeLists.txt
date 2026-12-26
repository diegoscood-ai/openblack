set(LNDTOOL lndtool.cpp)

source_group(apps\\lndtool FILES ${LNDTOOL})

# The plants' test land, made in code (testland/PlantTestLand.h): written by lndtool's testland command and read by the
# tests
add_library(lnd_testland STATIC testland/PlantTestLand.cpp testland/PlantTestLand.h)
target_link_libraries(lnd_testland PUBLIC lnd)
target_include_directories(lnd_testland PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/testland)
set_property(TARGET lnd_testland PROPERTY FOLDER "tools")

# lndtool textures: the lands' textures as PNGs and their catalog (textures/ExportTextures.h), by the engine's own
# keys and figure rule
add_library(lnd_textures STATIC textures/ExportTextures.cpp textures/ExportTextures.h)
target_link_libraries(lnd_textures PUBLIC openblack_lib lnd)
target_include_directories(lnd_textures PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/textures)
set_property(TARGET lnd_textures PROPERTY FOLDER "tools")

# lndtool ground: a land's ground as the mods' nature reads it, sampled on a grid into a TSV (ground/GroundDump.h)
add_library(lnd_ground STATIC ground/GroundDump.cpp ground/GroundDump.h)
target_link_libraries(lnd_ground PUBLIC openblack_lib lnd)
target_include_directories(lnd_ground PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/ground)
set_property(TARGET lnd_ground PROPERTY FOLDER "tools")

# lndtool plants: where a kind of the mods' nature grows on a land, placed block by block into a TSV
# (plants/PlantsDump.h); its kind is read as JSON with glwtool's copy of nlohmann's single header
add_library(lnd_plants STATIC plants/PlantsDump.cpp plants/PlantsDump.h)
target_link_libraries(lnd_plants PUBLIC openblack_lib lnd)
target_include_directories(lnd_plants PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/plants)
set_property(TARGET lnd_plants PROPERTY FOLDER "tools")

add_executable(lndtool ${LNDTOOL})

target_compile_definitions(lndtool PRIVATE CXXOPTS_NO_EXCEPTIONS)
target_link_libraries(lndtool PRIVATE lnd lnd_testland lnd_textures lnd_ground lnd_plants)
target_include_directories(lndtool PRIVATE ${CXXOPTS_INCLUDE_DIRS})

if (OPENBLACK_CLANG_TIDY_CHECKS)
  if (CLANG_TIDY)
    set_target_properties(lndtool PROPERTIES CXX_CLANG_TIDY ${CLANG_TIDY})
  else ()
    message("Clang-tidy checks requested but unavailable")
  endif ()
endif ()

if (MSVC)
  target_compile_definitions(lndtool PRIVATE _HAS_EXCEPTIONS=0)
  target_compile_options(lndtool PRIVATE /W4 /WX /EHs-c-)
else ()
  target_compile_options(
    lndtool PRIVATE -Wall -Wextra -pedantic -Werror -fno-exceptions
  )
endif ()
if (MSVC)
  target_compile_options(lnd_testland PRIVATE /W4 /WX)
else ()
  target_compile_options(lnd_testland PRIVATE -Wall -Wextra -pedantic -Werror)
endif ()

set_property(TARGET lndtool PROPERTY FOLDER "tools")
