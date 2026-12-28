# CONFIGURE_DEPENDS: an added, removed or renamed source, header or shader makes the build re-run CMake by itself
file(GLOB_RECURSE OPENBLACK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*.cpp")
# the mod loader is a library of its own (src/ModLoader), never linked into the game
list(FILTER OPENBLACK_SOURCES EXCLUDE REGEX "/src/ModLoader/")
if (NOT ANDROID)
  list(REMOVE_ITEM OPENBLACK_SOURCES "${CMAKE_CURRENT_LIST_DIR}/main.cpp")
endif ()
# openblack's own Bink video decoder: components/bink, compiled into openblack_lib rather than a library of its own,
# since it reads through the game's file system, decodes for the video player's interface and uses the game's 16-bit
# colours. The container (BinkFile.cpp) is always built, the decoder only with OPENBLACK_BINK_DECODER
file(GLOB OPENBLACK_BINK_SOURCES CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/components/bink/src/*.cpp"
)
file(GLOB OPENBLACK_BINK_HEADERS CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/components/bink/include/*.h"
)
if (NOT OPENBLACK_BINK_DECODER)
  list(FILTER OPENBLACK_SOURCES EXCLUDE REGEX "/src/Debug/VideoViewer[.]cpp$")
  list(FILTER OPENBLACK_BINK_SOURCES EXCLUDE REGEX
       "/components/bink/src/Bink(Blocks|Bundles|Decoder|Huffman)[.]cpp$"
  )
endif ()
file(GLOB_RECURSE OPENBLACK_HEADERS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*.h")
list(FILTER OPENBLACK_HEADERS EXCLUDE REGEX "/src/ModLoader/")
if (APPLE)
  file(GLOB_RECURSE OPENBLACK_OBJC_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*.mm")
  list(APPEND OPENBLACK_SOURCES "${OPENBLACK_OBJC_SOURCES}")
endif ()

set(OPENBLACK_RC ${CMAKE_SOURCE_DIR}/assets/resource/icon/openblack.rc)

file(GLOB OPENBLACK_IMGUI_VS_SHADERS CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/assets/shaders/imgui/vs_*.sc"
)
file(GLOB OPENBLACK_IMGUI_FS_SHADERS CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/assets/shaders/imgui/fs_*.sc"
)
bgfx_compile_shaders(
  AS_HEADERS
  TYPE VERTEX
  SHADERS ${OPENBLACK_IMGUI_VS_SHADERS}
  VARYING_DEF ${CMAKE_SOURCE_DIR}/assets/shaders/imgui/varying.def.sc
  OUTPUT_DIR ${CMAKE_BINARY_DIR}/include/generated/shaders/imgui
)
bgfx_compile_shaders(
  AS_HEADERS
  TYPE FRAGMENT
  SHADERS ${OPENBLACK_IMGUI_FS_SHADERS}
  VARYING_DEF ${CMAKE_SOURCE_DIR}/assets/shaders/imgui/varying.def.sc
  OUTPUT_DIR ${CMAKE_BINARY_DIR}/include/generated/shaders/imgui
)

file(GLOB OPENBLACK_VERTEX_SHADERS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/assets/shaders/vs_*.sc")
file(GLOB OPENBLACK_FRAGMENT_SHADERS CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/assets/shaders/fs_*.sc"
)
file(GLOB OPENBLACK_VARYING_DEF_FILE CONFIGURE_DEPENDS
     "${CMAKE_SOURCE_DIR}/assets/shaders/varying.def.sc"
)

bgfx_compile_shaders(
  AS_HEADERS
  TYPE VERTEX
  SHADERS ${OPENBLACK_VERTEX_SHADERS}
  VARYING_DEF ${OPENBLACK_VARYING_DEF_FILE}
  OUTPUT_DIR ${CMAKE_BINARY_DIR}/include/generated/shaders
)
bgfx_compile_shaders(
  AS_HEADERS
  TYPE FRAGMENT
  SHADERS ${OPENBLACK_FRAGMENT_SHADERS}
  VARYING_DEF ${OPENBLACK_VARYING_DEF_FILE}
  OUTPUT_DIR ${CMAKE_BINARY_DIR}/include/generated/shaders
)

# bgfx_compile_shaders only knows each shader's .sc and varying.def. The files a shader includes with #include "..."
# (the .sh helpers and the .sc another .sc builds on, followed through their own includes) become dependencies of that
# shader, so an edit to one rebuilds exactly the shaders that reach it. The shaders and what they include are also
# configure dependencies: an edit that adds an #include re-runs CMake, which finds the new file
function(openblack_shader_include_depends OUTPUT_DIR OUTPUT_SUFFIX)
  foreach (SHADER ${ARGN})
    set(PENDING ${SHADER})
    set(INCLUDED "")
    while (PENDING)
      list(POP_FRONT PENDING CURRENT)
      get_filename_component(CURRENT_DIR ${CURRENT} DIRECTORY)
      file(STRINGS ${CURRENT} INCLUDE_LINES REGEX "^[ \t]*#[ \t]*include[ \t]*\"")
      foreach (LINE ${INCLUDE_LINES})
        string(REGEX REPLACE "^[ \t]*#[ \t]*include[ \t]*\"([^\"]+)\".*$" "\\1" NAME "${LINE}")
        get_filename_component(INCLUDE_FILE ${NAME} ABSOLUTE BASE_DIR ${CURRENT_DIR})
        # else the first of the shaders' include folders that holds it (OPENBLACK_SHADER_SEARCH_DIRS, when set)
        foreach (SEARCH_DIR ${OPENBLACK_SHADER_SEARCH_DIRS})
          if (NOT EXISTS ${INCLUDE_FILE} AND EXISTS ${SEARCH_DIR}/${NAME})
            set(INCLUDE_FILE ${SEARCH_DIR}/${NAME})
          endif ()
        endforeach ()
        if (EXISTS ${INCLUDE_FILE} AND NOT INCLUDE_FILE IN_LIST INCLUDED)
          list(APPEND INCLUDED ${INCLUDE_FILE})
          list(APPEND PENDING ${INCLUDE_FILE})
        endif ()
      endforeach ()
    endwhile ()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${SHADER} ${INCLUDED})
    if (INCLUDED)
      # the first output of the shader's command (bgfx_compile_shaders: <OUTPUT_DIR>/glsl/<name>.bin.h, or .bin for a
      # mod's)
      get_filename_component(SHADER_NAME ${SHADER} NAME)
      add_custom_command(OUTPUT ${OUTPUT_DIR}/glsl/${SHADER_NAME}${OUTPUT_SUFFIX} APPEND DEPENDS ${INCLUDED})
    endif ()
  endforeach ()
endfunction ()
openblack_shader_include_depends(
  ${CMAKE_BINARY_DIR}/include/generated/shaders/imgui .bin.h ${OPENBLACK_IMGUI_VS_SHADERS} ${OPENBLACK_IMGUI_FS_SHADERS}
)
openblack_shader_include_depends(
  ${CMAKE_BINARY_DIR}/include/generated/shaders .bin.h ${OPENBLACK_VERTEX_SHADERS} ${OPENBLACK_FRAGMENT_SHADERS}
)

# The mods' shaders (docs/wiki/sdk/shaders.md): the Serapeum Library holds them, and the game embeds none.
# They are compiled with the base's shaders' include path, read only (the mods are lit as the land and the models are),
# for every backend the game's own are, into the build's mods/serapeum_library/shaders/<profile>/<name>.sc.bin, beside
# version.txt (the version they were built for: the SDK version and the base shader files they include, ModSdkVersion).
# The mods' installer copies that folder into
# Mods/serapeum_library/shaders
set(OPENBLACK_MOD_SHADERS_SOURCE ${CMAKE_SOURCE_DIR}/examples/mods/serapeum_library/shaders)
set(OPENBLACK_MOD_SHADERS_DIR ${CMAKE_BINARY_DIR}/mods/serapeum_library/shaders)
# Their include path, in order: the base's shaders, then the habitat mod's (habitat_at.sh, which the plant mods' shaders
# take from the habitat mod's folder). The one list the compile, the include depends and the version (every file they
# reach in it) all take
set(OPENBLACK_MOD_SHADER_INCLUDE_DIRS ${CMAKE_SOURCE_DIR}/assets/shaders ${CMAKE_SOURCE_DIR}/examples/mods/habitat/shaders)
string(REPLACE ";" "|" OPENBLACK_MOD_SHADER_INCLUDE_DIRS_ARG "${OPENBLACK_MOD_SHADER_INCLUDE_DIRS}")
file(GLOB OPENBLACK_MOD_VERTEX_SHADERS CONFIGURE_DEPENDS "${OPENBLACK_MOD_SHADERS_SOURCE}/vs_*.sc")
file(GLOB OPENBLACK_MOD_FRAGMENT_SHADERS CONFIGURE_DEPENDS "${OPENBLACK_MOD_SHADERS_SOURCE}/fs_*.sc")
bgfx_compile_shaders(
  TYPE VERTEX
  SHADERS ${OPENBLACK_MOD_VERTEX_SHADERS}
  VARYING_DEF ${OPENBLACK_VARYING_DEF_FILE}
  OUTPUT_DIR ${OPENBLACK_MOD_SHADERS_DIR}
  OUT_FILES_VAR OPENBLACK_MOD_VERTEX_OUTPUTS
  INCLUDE_DIRS ${OPENBLACK_MOD_SHADER_INCLUDE_DIRS}
)
bgfx_compile_shaders(
  TYPE FRAGMENT
  SHADERS ${OPENBLACK_MOD_FRAGMENT_SHADERS}
  VARYING_DEF ${OPENBLACK_VARYING_DEF_FILE}
  OUTPUT_DIR ${OPENBLACK_MOD_SHADERS_DIR}
  OUT_FILES_VAR OPENBLACK_MOD_FRAGMENT_OUTPUTS
  INCLUDE_DIRS ${OPENBLACK_MOD_SHADER_INCLUDE_DIRS}
)
set(OPENBLACK_SHADER_SEARCH_DIRS ${OPENBLACK_MOD_SHADER_INCLUDE_DIRS})
openblack_shader_include_depends(${OPENBLACK_MOD_SHADERS_DIR} .bin ${OPENBLACK_MOD_VERTEX_SHADERS} ${OPENBLACK_MOD_FRAGMENT_SHADERS})
unset(OPENBLACK_SHADER_SEARCH_DIRS)
add_custom_target(serapeum_library_shaders ALL DEPENDS ${OPENBLACK_MOD_VERTEX_OUTPUTS} ${OPENBLACK_MOD_FRAGMENT_OUTPUTS})
set_property(TARGET serapeum_library_shaders PROPERTY FOLDER "mods")
# a built shader whose source is gone is removed, so the installer never ships it (CMakeModules/PruneModShaders.cmake)
set(OPENBLACK_MOD_SHADER_NAMES "")
foreach(SHADER ${OPENBLACK_MOD_VERTEX_SHADERS} ${OPENBLACK_MOD_FRAGMENT_SHADERS})
  get_filename_component(SHADER_NAME ${SHADER} NAME_WE)
  list(APPEND OPENBLACK_MOD_SHADER_NAMES ${SHADER_NAME})
endforeach()
string(REPLACE ";" "|" OPENBLACK_MOD_SHADER_KEEP "${OPENBLACK_MOD_SHADER_NAMES}")
add_custom_command(
  TARGET serapeum_library_shaders
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -DSHADERS_DIR=${OPENBLACK_MOD_SHADERS_DIR} -DBINARY_DIR=${CMAKE_BINARY_DIR}
          -DKEEP=${OPENBLACK_MOD_SHADER_KEEP} -P ${CMAKE_SOURCE_DIR}/CMakeModules/PruneModShaders.cmake
  VERBATIM
)

list(APPEND OPENBLACK_SHADERS ${OPENBLACK_IMGUI_VS_SHADERS})
list(APPEND OPENBLACK_SHADERS ${OPENBLACK_IMGUI_FS_SHADERS})
list(APPEND OPENBLACK_SHADERS
     ${CMAKE_SOURCE_DIR}/assets/shaders/imgui/varying.def.sc
)
list(APPEND OPENBLACK_SHADERS ${OPENBLACK_VERTEX_SHADERS})
list(APPEND OPENBLACK_SHADERS ${OPENBLACK_FRAGMENT_SHADERS})
list(APPEND OPENBLACK_SHADERS ${OPENBLACK_VARYING_DEF_FILE})

if (ANDROID)
  add_library(openblack_lib SHARED)
  set_target_properties(
    openblack_lib PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin
  )
else ()
  add_library(openblack_lib STATIC)
endif ()

target_sources(
  openblack_lib
  PRIVATE ${OPENBLACK_SOURCES}
          ${OPENBLACK_HEADERS}
          ${OPENBLACK_BINK_SOURCES}
          ${OPENBLACK_BINK_HEADERS}
          ${OPENBLACK_RC}
          ${OPENBLACK_SHADERS}
          ${OPENBLACK_VERTEX_SHADERS}
          ${OPENBLACK_FRAGMENT_SHADERS}
          ${OPENBLACK_VARYING_DEF_FILE}
)
set_target_properties(openblack_lib PROPERTIES LINKER_LANGUAGE CXX)

# The script API's natives that are still stubs, which the debug Scripts panel shows
set(OPENBLACK_UNIMPLEMENTED_NATIVES
    ${CMAKE_BINARY_DIR}/include/generated/scripting/UnimplementedNatives.h
)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/include/generated/scripting)
add_custom_command(
  OUTPUT ${OPENBLACK_UNIMPLEMENTED_NATIVES}
  COMMAND
    ${CMAKE_COMMAND} -DSOURCE=${CMAKE_CURRENT_LIST_DIR}/CHLApi.cpp
    -DOUTPUT=${OPENBLACK_UNIMPLEMENTED_NATIVES} -P
    ${CMAKE_SOURCE_DIR}/CMakeModules/GenerateUnimplementedNatives.cmake
  DEPENDS ${CMAKE_CURRENT_LIST_DIR}/CHLApi.cpp
          ${CMAKE_SOURCE_DIR}/CMakeModules/GenerateUnimplementedNatives.cmake
  COMMENT "Listing the script API's unwritten natives"
)
target_sources(openblack_lib PRIVATE ${OPENBLACK_UNIMPLEMENTED_NATIVES})
# The mod SDK's version: the hash of its SDK-facing headers (src/ModSdk), compiled into the game and the mod loader
# library alike. It runs at every build and writes the header only when the hash changes
set(OPENBLACK_MOD_SDK_VERSION ${CMAKE_BINARY_DIR}/include/generated/ModSdk/ModSdkVersion.h)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/include/generated/ModSdk)
# The mods' shaders' version beside it: the SDK version and every file of their include path the Serapeum Library's
# shaders include (OPENBLACK_MOD_SHADER_INCLUDE_DIRS), written into the Serapeum Library's shaders/version.txt and
# compiled into the game, so a build against other included files is refused
set(OPENBLACK_MOD_SHADERS_VERSION ${CMAKE_BINARY_DIR}/include/generated/ModSdk/ModShadersVersion.h)
add_custom_target(
  ModSdkVersion
  BYPRODUCTS ${OPENBLACK_MOD_SDK_VERSION} ${OPENBLACK_MOD_SHADERS_VERSION}
  COMMAND
    ${CMAKE_COMMAND} -DSDK_DIR=${CMAKE_CURRENT_LIST_DIR}/ModSdk -DOUTPUT=${OPENBLACK_MOD_SDK_VERSION}
    -DSHADERS_DIR=${OPENBLACK_MOD_SHADERS_SOURCE} -DSHADERS_INCLUDE_DIRS=${OPENBLACK_MOD_SHADER_INCLUDE_DIRS_ARG}
    -DSHADERS_OUTPUT=${OPENBLACK_MOD_SHADERS_VERSION} -DVARYING_DEF=${OPENBLACK_VARYING_DEF_FILE}
    -DVERSION_TXT=${OPENBLACK_MOD_SHADERS_DIR}/version.txt -P ${CMAKE_SOURCE_DIR}/CMakeModules/GenerateModSdkVersion.cmake
  COMMENT "Hashing the mod SDK's headers and the shader files the mods' shaders include"
  VERBATIM
)
add_dependencies(openblack_lib ModSdkVersion)
# the Serapeum Library's shaders/version.txt is written with the SDK version
add_dependencies(serapeum_library_shaders ModSdkVersion)
# openblack's own Bink video decoder (OPENBLACK_BINK_DECODER): the debug GUI's Video window
if (OPENBLACK_BINK_DECODER)
  target_compile_definitions(openblack_lib PUBLIC OPENBLACK_BINK_DECODER)
endif ()
# The audio decoders give the samples of the decoder they replaced only with single precision operations as written:
# no fused multiply-adds (MSVC's /fp:precise does not contract them)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Audio/Codec/MpegAudio.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the leash rope and the temple's leash posts step with the original's single precision sums, which their tests pin
  # bit for bit
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Creature/LeashRope.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the leash pull's length and the rope's pick, in the original's single precision order, which their tests pin
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Creature/LeashPull.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the place a creature makes a portion of food at, with the original's single precision sum of squares
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Creature/CreatureEating.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Worship/LeashPosts.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the worship icons' charge visual, in the original's single precision order, which its tests pin
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Worship/IconChargeVisual.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the ring of light round a worship site's altar, in the original's single precision order, which its tests pin
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Worship/TotemRing.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the chain ribbons' corners, which their test pins bit for bit
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Graphics/ChainRibbon.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the wall-hugging walk's rules, in the original's single precision order, which their tests pin
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/WallHugRules.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the camera's look at a creature, in the original's single precision order, which its tests pin
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/Creature/CreatureAttention.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the computer players' minds: the weighing and the score rules, in the original's single precision order, which
  # their tests pin bit for bit
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/ComputerPlayerMind.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/ComputerPlayerScores.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/ComputerPlayerScoresCreature.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/ComputerPlayerScoresTown.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/ComputerPlayerScoresDefeat.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the land blocks an object marks out of date, in the original's single precision order, which their tests pin
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/3D/BlockTextureQueue.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
  # the trees' sway step, in the original's single precision order, which its tests pin bit for bit
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/Systems/Implementations/VegetationSystem.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif ()
# a saved game's load looks through every class of saved record, more sections than an object file holds by default
if (MSVC)
  set_source_files_properties(${CMAKE_CURRENT_LIST_DIR}/ECS/SavedWorldLoad.cpp PROPERTIES COMPILE_OPTIONS /bigobj)
endif ()

target_include_directories(
  openblack_lib
  PUBLIC ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_SOURCE_DIR}/components/bink/include
         ${CMAKE_BINARY_DIR}/include # For shaders and other bin2c
         ${Stb_INCLUDE_DIR}
)
# Our headers include the camera editor's file's (ECS/Components/MobileWalkPath.h through 3D/CameraTrack.h)
target_link_libraries(openblack_lib PUBLIC edt)
target_link_libraries(
  openblack_lib
  PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:-SAFESEH:NO>"
          l3d
          pack
          lnd
          anm
          glw
          morph
          rawimage
          cam
          edt
          gestures
          dance
          helpstats
          onlinemap
          imgui::imgui
          imgui_user
          ScriptLibrary
          lhvmdecompiler
          lhvmcompiler
          glm::glm
          EnTT::EnTT
          bgfx::bgfx
          OpenAL::OpenAL
          minizip::minizip
  PUBLIC spdlog::spdlog
         # The mind file's types are part of the creature code's interfaces
         creaturemind
         # The particle file, light map and enum header types are part of the particle code's interfaces
         psys
         # The saved games' slots and info file are part of the save service's interface
         gamesave
         # The lobby service's shapes are part of the lobby client's interface
         lobbyapi
)
target_include_directories(openblack_lib PRIVATE ${CXXOPTS_INCLUDE_DIRS})

if (OPENBLACK_CLANG_TIDY_CHECKS)
  if (CLANG_TIDY)
    if (MSVC)
      # as for now, /EHsc has to be passed manually to clang-tidy
      # see https://gitlab.kitware.com/cmake/cmake/-/issues/20512
      set_target_properties(
        openblack_lib PROPERTIES CXX_CLANG_TIDY
                                 "${CLANG_TIDY};--extra-arg=/EHsc"
      )
    else ()
      set_target_properties(
        openblack_lib PROPERTIES CXX_CLANG_TIDY ${CLANG_TIDY}
      )
    endif ()
  else ()
    message("Clang-tidy checks requested but unavailable")
  endif ()
endif ()

if (ANDROID)
  target_link_libraries(openblack_lib PRIVATE EGL)
elseif (UNIX)
  find_library(WAYLAND wayland-egl)
  if (WAYLAND)
    target_link_libraries(openblack_lib PRIVATE ${WAYLAND})
  endif ()
endif ()

if (VCPKG_TARGET_ANDROID)
  # openblack_lib need to forward the JNI exports from SDL2 so the Activity can start main
  target_link_libraries(
    openblack_lib PUBLIC -Wl,--whole-archive SDL2::SDL2 -Wl,--no-whole-archive
  )
else ()
  target_link_libraries(
    openblack_lib
    PUBLIC $<TARGET_NAME_IF_EXISTS:SDL2::SDL2main>
           $<IF:$<TARGET_EXISTS:SDL2::SDL2>,SDL2::SDL2,SDL2::SDL2-static>
  )
endif ()

if (WIN32)
  # The crash handler's stack traces and minidumps
  target_link_libraries(openblack_lib PRIVATE dbghelp)
  # The shell's file dialogs
  target_link_libraries(openblack_lib PRIVATE ole32 shell32 uuid)
endif ()

target_compile_definitions(
  openblack_lib
  # glm's conventions are part of the library's interface: everything that includes its headers (the tests, the tools)
  # must expand glm's inline functions the same way, or two definitions of one function reach the linker
  PUBLIC
    "GLM_FORCE_LEFT_HANDED"
    "GLM_FORCE_RADIANS"
    "GLM_ENABLE_EXPERIMENTAL"
  PRIVATE
    # "IMGUI_DISABLE_OBSOLETE_FUNCTIONS"
    # Compile-time optimize out log messages (debug level if debug, else info)
    "SPDLOG_ACTIVE_LEVEL=$<IF:$<CONFIG:DEBUG>,SPDLOG_LEVEL_DEBUG,SPDLOG_LEVEL_INFO>"
    # Suppress WinMain() and main hijacking, provided by SDL
    "SDL_MAIN_HANDLED"
  PUBLIC "$<$<CONFIG:DEBUG>:OPENBLACK_DEBUG>"
)

if (MSVC)
  target_compile_definitions(
    openblack_lib
    PRIVATE
      # Get rid of useless crud from windows.h
      NOMINMAX
      WIN32_LEAN_AND_MEAN
      # disable CRT warnings on windows cause they're annoying as shit and we use C
      # functions everywhere
      _CRT_SECURE_NO_WARNINGS
  )

  target_compile_options(
    openblack_lib
    PRIVATE # Level 4 warnings
            /W4
            # Disable nonstandard extension used: nameless struct/union from glm
            /wd4201
            # Enables stricter C++ standards conformance checks
            /permissive-
            # Set correct version of c++
            /Zc:__cplusplus
            # Use utf-8 for std::print and fmt/spdlog
            /utf-8
  )

  if (OPENBLACK_WARNINGS_AS_ERRORS)
    target_compile_options(openblack_lib PRIVATE /WX)
  endif ()
else ()
  target_compile_options(
    openblack_lib
    PRIVATE -Wall
            -Wextra
            -pedantic
            -Wno-unused-private-field
            -Wno-unused-variable
            -Wno-unused-parameter
            # stb_image_write.h
            -Wno-missing-field-initializers
            -Wno-deprecated-declarations
  )

  if (OPENBLACK_TRACE_TIME AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(openblack_lib PRIVATE -ftime-trace)
  endif ()
  if (OPENBLACK_WARNINGS_AS_ERRORS)
    target_compile_options(openblack_lib PRIVATE -Werror)
  endif ()
endif ()

# Precompiled header: third-party and standard headers that most sources reach through Locator.h, ECS/Registry.h and
# the components. No project headers: they change often, and a change would rebuild every source. Off with clang-tidy,
# which cannot read an MSVC precompiled header
if (OPENBLACK_USE_PCH AND NOT OPENBLACK_CLANG_TIDY_CHECKS)
  target_precompile_headers(openblack_lib PRIVATE ${OPENBLACK_PCH_HEADERS})
  if (APPLE)
    set_source_files_properties(${OPENBLACK_OBJC_SOURCES} PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
  endif ()
endif ()

set_property(
  DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT openblack
)
source_group(
  TREE ${CMAKE_CURRENT_LIST_DIR} FILES ${OPENBLACK_SOURCES}
                                       ${OPENBLACK_HEADERS}
)
source_group(
  TREE ${CMAKE_SOURCE_DIR}/components/bink
  PREFIX bink
  FILES ${OPENBLACK_BINK_SOURCES} ${OPENBLACK_BINK_HEADERS}
)

foreach (SHADER ${OPENBLACK_SHADERS})
  source_group("Shaders" FILES "${SHADER}")
endforeach ()

if (ANDROID)
  add_library(openblack ALIAS openblack_lib)
else ()
  add_executable(openblack main.cpp)
  target_link_libraries(openblack PRIVATE openblack_lib)
  # built with the game and loaded at start-up when it is there; not linked
  add_subdirectory(ModLoader)
  add_dependencies(openblack ModLoader)
  if (MSVC)
    # Debug builds are console programs. The others are window programs, which open no console: a player's game logs
    # to its file, while a run given output (a pipe or a file, as every check's) still writes there, and debug mode or
    # the help with none takes a console (Common/Console.h)
    set_target_properties(
      openblack PROPERTIES LINK_FLAGS_DEBUG "/SUBSYSTEM:CONSOLE"
    )
    target_compile_definitions(openblack PRIVATE $<$<CONFIG:DEBUG>:_CONSOLE>)
    set_target_properties(
      openblack PROPERTIES LINK_FLAGS_RELWITHDEBINFO "/SUBSYSTEM:WINDOWS"
    )
    set_target_properties(
      openblack PROPERTIES LINK_FLAGS_RELEASE "/SUBSYSTEM:WINDOWS"
    )
    set_target_properties(
      openblack PROPERTIES LINK_FLAGS_MINSIZEREL "/SUBSYSTEM:WINDOWS"
    )
    # Release builds write openblack.pdb beside the exe, the code unchanged: /OPT:REF and /OPT:ICF keep the Release
    # linker's removal and folding of code, which /DEBUG would otherwise turn off
    target_link_options(
      openblack PRIVATE $<$<CONFIG:Release>:/DEBUG>
      $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>
    )
  endif ()

  if (EMSCRIPTEN)
    # Must be run from project root using `emrun --no_browser --serve_after_close --serve_after_exit .`
    # Browser should point to http://localhost:6931/emscripten-vcpkg/bin/Debug/openblack.html?-g&relative/path/to/game/files
    set_target_properties(
      openblack
      PROPERTIES
        COMPILE_FLAGS_DEBUG "-g3 -gsource-map"
        LINK_FLAGS_DEBUG "-g3 -gsource-map"
        COMPILE_FLAGS "-s USE_SDL=2 -fexceptions"
        #COMPILE_FLAGS "-s USE_SDL=2 -s USE_PTHREADS=1"
        LINK_FLAGS
        "-s USE_SDL=2 -s FULL_ES3=1 -s GL_ASSERTIONS=1 -s USE_WEBGL2=1 -s TOTAL_MEMORY=128MB -fexceptions --emrun"
        #LINK_FLAGS "-s USE_SDL=2 -s FULL_ES3=1 -s GL_ASSERTIONS=1 -s USE_WEBGL2=1 -s USE_PTHREADS=1 -s TOTAL_MEMORY=128MB --emrun"
        SUFFIX ".html"
    )
  elseif (APPLE)
    set(OPENBLACK_ICON_SOURCE_DIR ${CMAKE_SOURCE_DIR}/assets/resource/icon)
    set(OPENBLACK_ICON_BINARY_DIR ${CMAKE_BINARY_DIR}/assets/resource/icon)
    set(OPENBLACK_ICON_SOURCE
        ${OPENBLACK_ICON_SOURCE_DIR}/openblack-400x400.png
    )
    set(OPENBLACK_ICONSET_BINARY_DIR
        ${OPENBLACK_ICON_BINARY_DIR}/openblack.iconset
    )
    set(OPENBLACK_ICONSET_BINARY ${OPENBLACK_ICON_BINARY_DIR}/openblack.icns)
    add_custom_command(
      OUTPUT ${OPENBLACK_ICONSET_BINARY}
      COMMENT "Generate MacOSX bundle icon set"
      COMMAND ${CMAKE_COMMAND} -E make_directory ${OPENBLACK_ICONSET_BINARY_DIR}
      COMMAND sips -z 16 16 ${OPENBLACK_ICON_SOURCE_DIR}/openblack-256x256.png
              --out ${OPENBLACK_ICONSET_BINARY_DIR}/icon_16x16.png
      COMMAND sips -z 32 32 ${OPENBLACK_ICON_SOURCE_DIR}/openblack-256x256.png
              --out ${OPENBLACK_ICONSET_BINARY_DIR}/icon_32x32.png
      COMMAND
        ${CMAKE_COMMAND} -E copy
        ${OPENBLACK_ICON_SOURCE_DIR}/openblack-64x64.png
        ${OPENBLACK_ICONSET_BINARY_DIR}/icon_64x64.png
      COMMAND
        ${CMAKE_COMMAND} -E copy
        ${OPENBLACK_ICON_SOURCE_DIR}/openblack-128x128.png
        ${OPENBLACK_ICONSET_BINARY_DIR}/icon_128x128.png
      COMMAND
        ${CMAKE_COMMAND} -E copy
        ${OPENBLACK_ICON_SOURCE_DIR}/openblack-256x256.png
        ${OPENBLACK_ICONSET_BINARY_DIR}/icon_256x256.png
      COMMAND
        ${CMAKE_COMMAND} -E copy
        ${OPENBLACK_ICON_SOURCE_DIR}/openblack-400x400.png
        ${OPENBLACK_ICONSET_BINARY_DIR}/icon_400x400.png
      COMMAND iconutil -c icns ${OPENBLACK_ICONSET_BINARY_DIR} -o
              ${OPENBLACK_ICONSET_BINARY}
    )
    set_source_files_properties(
      ${OPENBLACK_ICONSET_BINARY} PROPERTIES MACOSX_PACKAGE_LOCATION
                                             "Resources"
    )
    target_sources(openblack PRIVATE ${OPENBLACK_ICONSET_BINARY})
    set_target_properties(
      openblack
      PROPERTIES MACOSX_BUNDLE_GUI_IDENTIFIER org.openblack.openblack
                 MACOSX_BUNDLE_ICON_FILE openblack.icns
                 MACOSX_BUNDLE_BUNDLE_VERSION ${openblack_VERSION}
                 MACOSX_BUNDLE_SHORT_VERSION_STRING ${openblack_VERSION}
    )
  endif ()

  # Installation configuration
  install(
    TARGETS openblack
    BUNDLE DESTINATION bundle
    RUNTIME DESTINATION bin
  )
  if (UNIX)
    install(
      FILES
        "${CMAKE_SOURCE_DIR}/assets/resource/shortcut/org.openblack.openblack.desktop"
      DESTINATION "share/applications"
    )
    foreach (RES 64 128 256)
      install(
        FILES
          "${CMAKE_SOURCE_DIR}/assets/resource/icon/openblack-${RES}x${RES}.png"
        DESTINATION "share/icons/hicolor/${RES}x${RES}/apps"
        RENAME "openblack.png"
      )
    endforeach ()
  endif ()

endif ()
