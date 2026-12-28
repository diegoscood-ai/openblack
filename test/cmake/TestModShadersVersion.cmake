# The mods' shaders' version (CMakeModules/GenerateModSdkVersion.cmake) on made-up files: the same files give the same
# version; one changed byte in a base header the mods' shaders include, directly or through another header, gives
# another; a base header no mod shader includes changes nothing. The same for a second include folder (the habitat
# mod's): a file reached there moves it, one not reached does not, and a name the first folder also holds is the
# first's (the compiler's order).
#
# Usage: cmake -DSCRIPT=<GenerateModSdkVersion.cmake> -DWORK=<an empty folder> -P TestModShadersVersion.cmake

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/sdk" "${WORK}/base" "${WORK}/extra" "${WORK}/mod")
file(WRITE "${WORK}/sdk/ModSdkThing.h" "#pragma once\n")
file(WRITE "${WORK}/base/varying.def.sc" "vec4 v_colour : COLOR0;\n")
file(WRITE "${WORK}/base/haze.sh" "#include \"fog.sh\"\nvec4 haze() { return fog(); }\n")
file(WRITE "${WORK}/base/fog.sh" "vec4 fog() { return vec4_splat(0.0); }\n")
file(WRITE "${WORK}/base/unused.sh" "vec4 unused() { return vec4_splat(1.0); }\n")
file(WRITE "${WORK}/mod/vs_thing.sc" "#include <bgfx_shader.sh>\n#include \"haze.sh\"\n#include \"sway.sh\"\n#include \"habitat_at.sh\"\n")
file(WRITE "${WORK}/extra/habitat_at.sh" "vec4 habitat() { return vec4_splat(4.0); }\n")
file(WRITE "${WORK}/extra/unread.sh" "vec4 unread() { return vec4_splat(5.0); }\n")
file(WRITE "${WORK}/extra/fog.sh" "vec4 fog() { return vec4_splat(6.0); }\n")
file(WRITE "${WORK}/mod/sway.sh" "vec4 sway() { return vec4_splat(2.0); }\n")

function(version_of out)
  execute_process(
    COMMAND
      ${CMAKE_COMMAND} -DSDK_DIR=${WORK}/sdk -DOUTPUT=${WORK}/ModSdkVersion.h -DSHADERS_DIR=${WORK}/mod
      -DSHADERS_INCLUDE_DIRS=${WORK}/base|${WORK}/extra -DSHADERS_OUTPUT=${WORK}/ModShadersVersion.h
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

file(WRITE "${WORK}/extra/habitat_at.sh" "vec4 habitat() { return vec4_splat(4.5); }\n")
version_of(habitat)
expect("a byte of an included file in the second include folder" "${sdk}" "${habitat}" FALSE)

file(WRITE "${WORK}/extra/unread.sh" "vec4 unread() { return vec4_splat(7.0); }\n")
version_of(unread)
expect("a file of the second include folder no mod shader includes" "${habitat}" "${unread}" TRUE)

file(WRITE "${WORK}/extra/fog.sh" "vec4 fog() { return vec4_splat(8.0); }\n")
version_of(shadowed)
expect("a name the first include folder holds too" "${unread}" "${shadowed}" TRUE)

file(REMOVE_RECURSE "${WORK}")
message(STATUS "the mods' shaders' version: all cases pass")
