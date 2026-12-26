# PruneModShaders.cmake: removes the Serapeum Library's built shaders whose source is gone, so the mods' installer
# never ships a stale one. Run as a script:
#   cmake -DSHADERS_DIR=<build>/mods/serapeum_library/shaders -DBINARY_DIR=<build> -DKEEP=<name|name|...> -P PruneModShaders.cmake
# KEEP holds the shader names whose sources exist (vs_grass, fs_grass, ...). Only <SHADERS_DIR>/<profile>/*.sc.bin are
# ever removed, and only inside the build tree; an empty KEEP removes nothing and fails, so a broken glob cannot wipe
# every shader.

if(NOT DEFINED SHADERS_DIR OR NOT DEFINED BINARY_DIR)
  message(FATAL_ERROR "PruneModShaders: SHADERS_DIR and BINARY_DIR are needed")
endif()
file(TO_CMAKE_PATH "${SHADERS_DIR}" shaders_dir)
file(TO_CMAKE_PATH "${BINARY_DIR}" binary_dir)
string(FIND "${shaders_dir}" "${binary_dir}/" in_build)
if(NOT in_build EQUAL 0 OR NOT shaders_dir MATCHES "/mods/serapeum_library/shaders$")
  message(FATAL_ERROR "PruneModShaders: refusing ${shaders_dir}: not the build tree's mods/serapeum_library/shaders")
endif()
string(REPLACE "|" ";" keep "${KEEP}")
list(LENGTH keep kept)
if(kept EQUAL 0)
  message(FATAL_ERROR "PruneModShaders: no shader names given; nothing removed")
endif()

file(GLOB profiles LIST_DIRECTORIES true "${shaders_dir}/*")
foreach(profile IN LISTS profiles)
  if(NOT IS_DIRECTORY "${profile}")
    continue()
  endif()
  file(GLOB built "${profile}/*.sc.bin")
  foreach(bin IN LISTS built)
    get_filename_component(file_name "${bin}" NAME)
    string(REGEX REPLACE "\\.sc\\.bin$" "" name "${file_name}")
    list(FIND keep "${name}" found)
    if(found EQUAL -1)
      file(REMOVE "${bin}")
      message(STATUS "PruneModShaders: removed ${bin}, its source is gone")
    endif()
  endforeach()
endforeach()
