# The mod SDK's version: a hash of every SDK-facing header (src/ModSdk), compiled into both the game and the mod loader
# library, so the two agree only when they were built from the same SDK. Any change to those headers moves it; a game
# whose SDK moved without the library being rebuilt with it starts unmodded.
#
# The headers are hashed by name and content, sorted by name, with their line endings made the same, so a checkout on
# any platform gives the same version. The header is written only when the version changes, so that nothing recompiles
# otherwise.
#
# Usage: cmake -DSDK_DIR=<src/ModSdk> -DOUTPUT=<header> -P GenerateModSdkVersion.cmake
#
# With -DSHADERS_DIR=<core's shaders> -DSHADERS_INCLUDE_DIRS=<folder|folder|...> -DSHADERS_OUTPUT=<header>
# [-DVARYING_DEF=<varying.def.sc>] [-DVERSION_TXT=<core's shaders/version.txt>] it also writes the mods' shaders'
# version: the SDK version together with every base shader file the mods' shaders include, followed through their
# includes (and the varyings they are compiled with). A core mod built against other base headers then names
# another version and is refused. Files the include path does not hold (bgfx's own headers) are not followed.
# SHADERS_INCLUDE_DIRS is the shaders' own include path, in the compiler's order (src/CMakeLists.txt's
# OPENBLACK_MOD_SHADER_INCLUDE_DIRS, "|" between): the base's shaders, then the habitat mod's; every file the core's
# shaders reach in any of them counts, named by its folder's place in the list and its path there.

file(GLOB headers RELATIVE "${SDK_DIR}" "${SDK_DIR}/*.h")
list(SORT headers)
set(all "")
foreach (header IN LISTS headers)
  file(READ "${SDK_DIR}/${header}" text)
  string(REPLACE "\r" "" text "${text}")
  string(APPEND all "${header}\n${text}\n")
endforeach ()
string(SHA256 version "${all}")

set(content
    "// Generated at build time by CMakeModules/GenerateModSdkVersion.cmake from the SDK-facing headers (src/ModSdk):\n"
)
string(APPEND content "// do not edit. The game and the mod loader library compile the same value.\n")
string(APPEND content "#pragma once\n\n")
string(APPEND content "inline constexpr char k_ModSdkVersion[] = \"${version}\";\n")

set(old "")
if (EXISTS "${OUTPUT}")
  file(READ "${OUTPUT}" old)
endif ()
if (NOT old STREQUAL content)
  file(WRITE "${OUTPUT}" "${content}")
endif ()
# The mods' shaders' version: the SDK version, then each base file the mods' shaders reach through their includes, by
# name and content (line endings made the same), sorted by name
if (NOT DEFINED SHADERS_DIR)
  return()
endif ()
string(REPLACE "|" ";" include_dirs "${SHADERS_INCLUDE_DIRS}")
file(GLOB pending "${SHADERS_DIR}/*.sc" "${SHADERS_DIR}/*.sh")
set(seen "")
while (pending)
  list(POP_FRONT pending file)
  get_filename_component(file "${file}" ABSOLUTE)
  if (file IN_LIST seen)
    continue()
  endif ()
  list(APPEND seen "${file}")
  file(READ "${file}" text)
  string(REGEX MATCHALL "#[ \t]*include[ \t]*[<\"][^>\"]+[>\"]" includes "${text}")
  foreach (include IN LISTS includes)
    string(REGEX REPLACE "^#[ \t]*include[ \t]*[<\"]([^>\"]+)[>\"]$" "\\1" name "${include}")
    get_filename_component(here "${file}" DIRECTORY)
    if (EXISTS "${here}/${name}")
      list(APPEND pending "${here}/${name}")
    elseif (EXISTS "${SHADERS_DIR}/${name}")
      list(APPEND pending "${SHADERS_DIR}/${name}")
    else ()
      foreach (dir IN LISTS include_dirs)
        if (EXISTS "${dir}/${name}")
          list(APPEND pending "${dir}/${name}")
          break()
        endif ()
      endforeach ()
    endif ()
  endforeach ()
endwhile ()
# each file the walk reached in an include folder, as "<the folder's place>:<its path there>" (the first folder that
# holds it, as the compiler takes it); the core's own files are the mod's and do not count
function(name_in_include_dirs file out_name out_path)
  set(index 0)
  foreach (dir IN LISTS include_dirs)
    get_filename_component(dir "${dir}" ABSOLUTE)
    file(RELATIVE_PATH name "${dir}" "${file}")
    if (NOT name MATCHES "^\\.\\." AND NOT IS_ABSOLUTE "${name}")
      set(${out_name} "${index}:${name}" PARENT_SCOPE)
      set(${out_path} "${file}" PARENT_SCOPE)
      return()
    endif ()
    math(EXPR index "${index} + 1")
  endforeach ()
  set(${out_name} "" PARENT_SCOPE)
endfunction ()
set(named "")
foreach (file IN LISTS seen)
  name_in_include_dirs("${file}" name path)
  if (name)
    list(APPEND named "${name}|${path}")
  endif ()
endforeach ()
if (DEFINED VARYING_DEF AND EXISTS "${VARYING_DEF}")
  get_filename_component(varying "${VARYING_DEF}" ABSOLUTE)
  name_in_include_dirs("${varying}" name path)
  if (name)
    list(APPEND named "${name}|${path}")
  endif ()
endif ()
list(REMOVE_DUPLICATES named)
list(SORT named)
set(all "sdk ${version}\n")
foreach (entry IN LISTS named)
  string(FIND "${entry}" "|" bar)
  string(SUBSTRING "${entry}" 0 ${bar} name)
  math(EXPR from "${bar} + 1")
  string(SUBSTRING "${entry}" ${from} -1 path)
  file(READ "${path}" text)
  string(REPLACE "\r" "" text "${text}")
  string(APPEND all "${name}\n${text}\n")
endforeach ()
string(SHA256 shaders_version "${all}")

set(content "// Generated at build time by CMakeModules/GenerateModSdkVersion.cmake from the SDK version\n")
string(APPEND content "// and the base shader files the mods' shaders include: do not edit.\n")
string(APPEND content "// core's shaders/version.txt names the same value.\n")
string(APPEND content "#pragma once\n\n")
string(APPEND content "inline constexpr char k_ModShadersVersion[] = \"${shaders_version}\";\n")
set(old "")
if (EXISTS "${SHADERS_OUTPUT}")
  file(READ "${SHADERS_OUTPUT}" old)
endif ()
if (NOT old STREQUAL content)
  file(WRITE "${SHADERS_OUTPUT}" "${content}")
endif ()
# core's shader builds name the version they were built for (src/Graphics/ModShaders.h), as the game checks
if (DEFINED VERSION_TXT)
  set(old_txt "")
  if (EXISTS "${VERSION_TXT}")
    file(READ "${VERSION_TXT}" old_txt)
  endif ()
  if (NOT old_txt STREQUAL "${shaders_version}\n")
    file(WRITE "${VERSION_TXT}" "${shaders_version}\n")
  endif ()
endif ()
