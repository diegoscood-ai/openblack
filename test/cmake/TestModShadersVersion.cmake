# The mods' shaders' version (CMakeModules/GenerateModSdkVersion.cmake) on made-up files: the same files give the same
# version; one changed byte in a base header the mods' shaders include, directly or through another header, gives
# another; a base header no mod shader includes changes nothing.
#
# Usage: cmake -DSCRIPT=<GenerateModSdkVersion.cmake> -DWORK=<an empty folder> -P TestModShadersVersion.cmake

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/sdk" "${WORK}/base" "${WORK}/mod")
file(WRITE "${WORK}/sdk/ModSdkThing.h" "#pragma once\n")
file(WRITE "${WORK}/base/varying.def.sc" "vec4 v_colour : COLOR0;\n")
file(WRITE "${WORK}/base/haze.sh" "#include \"fog.sh\"\nvec4 haze() { return fog(); }\n")
file(WRITE "${WORK}/base/fog.sh" "vec4 fog() { return vec4_splat(0.0); }\n")
file(WRITE "${WORK}/base/unused.sh" "vec4 unused() { return vec4_splat(1.0); }\n")
file(WRITE "${WORK}/mod/vs_thing.sc" "#include <bgfx_shader.sh>\n#include \"haze.sh\"\n#include \"sway.sh\"\n")
file(WRITE "${WORK}/mod/sway.sh" "vec4 sway() { return vec4_splat(2.0); }\n")

function(version_of out)
  execute_process(
    COMMAND
      ${CMAKE_COMMAND} -DSDK_DIR=${WORK}/sdk -DOUTPUT=${WORK}/ModSdkVersion.h -DSHADERS_DIR=${WORK}/mod
      -DSHADERS_INCLUDE_DIR=${WORK}/base -DSHADERS_OUTPUT=${WORK}/ModShadersVersion.h
      -DVARYING_DEF=${WORK}/base/varying.def.sc -DVERSION_TXT=${WORK}/version.txt -P ${SCRIPT}
    RESULT_VARIABLE result
  )
  if (NOT result EQUAL 0)
    message(FATAL_ERROR "the version script failed: ${result}")
  endif ()
  file(READ "${WORK}/version.txt" text)
  file(READ "${WORK}/ModShadersVersion.h" header)
  string(STRIP "${text}" text)
  if (NOT header MATCHES "\"${text}\"")
    message(FATAL_ERROR "version.txt (${text}) is not the header's value")
  endif ()
  set(${out} "${text}" PARENT_SCOPE)
endfunction()

function(expect what first second same)
  if (same AND NOT first STREQUAL second)
    message(FATAL_ERROR "${what}: the version moved (${first} to ${second})")
  elseif (NOT same AND first STREQUAL second)
    message(FATAL_ERROR "${what}: the version stayed ${first}")
  endif ()
endfunction()

version_of(start)
version_of(again)
expect("the same files" "${start}" "${again}" TRUE)

file(WRITE "${WORK}/base/unused.sh" "vec4 unused() { return vec4_splat(3.0); }\n")
version_of(unused)
expect("a base header no mod shader includes" "${start}" "${unused}" TRUE)

file(WRITE "${WORK}/base/haze.sh" "#include \"fog.sh\"\nvec4 haze() { return fog(); }\n ")
version_of(haze)
expect("one byte more in an included base header" "${start}" "${haze}" FALSE)

file(WRITE "${WORK}/base/fog.sh" "vec4 fog() { return vec4_splat(0.5); }\n")
version_of(fog)
expect("a byte of a header included through another" "${haze}" "${fog}" FALSE)

file(WRITE "${WORK}/base/varying.def.sc" "vec4 v_colour : COLOR1;\n")
version_of(varying)
expect("the varyings" "${fog}" "${varying}" FALSE)

file(WRITE "${WORK}/sdk/ModSdkThing.h" "#pragma once\n// changed\n")
version_of(sdk)
expect("an SDK header" "${varying}" "${sdk}" FALSE)

file(REMOVE_RECURSE "${WORK}")
message(STATUS "the mods' shaders' version: all cases pass")
