# The mod loader: a shared library of its own, never linked into the game, which loads it at start-up when it is there.
# It depends on the standard library and Lua, which only it carries: Lua compiled as C++, static (vcpkg-overlay-ports/lua),
# and sol2 for the bindings' usertypes
find_package(unofficial-lua-cpp CONFIG REQUIRED)
find_package(sol2 CONFIG REQUIRED)
add_library(
  ModLoader SHARED
  ModLoader.cpp
  LoadOrder.cpp
  LoadOrder.h
  ModManifest.cpp
  ModManifest.h
  ModText.cpp
  ModText.h
  LuaScripts.cpp
  LuaScripts.h
  ScriptRules.cpp
  ScriptRules.h
  PlantWords.cpp
  PlantWords.h
  CritterMovement.cpp
  CritterMovement.h
  Preview.cpp
  Preview.h
  Animation.cpp
  Animation.h
  ModelImport.cpp
  ModelImport.h
  MeshNormals.cpp
  MeshNormals.h
  Json.cpp
  Json.h
  ${CMAKE_CURRENT_SOURCE_DIR}/../ModSdk/ModLoader.h
  ${CMAKE_CURRENT_SOURCE_DIR}/../ModSdk/ModSdkScripts.h
  ${CMAKE_CURRENT_SOURCE_DIR}/../ModSdk/ModSdkModel.h
)
target_compile_definitions(ModLoader PRIVATE MODLOADER_BUILD)
target_link_libraries(ModLoader PRIVATE lua-cpp sol2::sol2)
# bimg's encoder, for the retexture mods' compressed pictures (ModLoader_EncodeBc): in the library only, so the game's own
# size does not change
target_link_libraries(ModLoader PRIVATE bgfx::bimg_encode bgfx::bimg bgfx::bx)
# stb_image's PNG decoder and cgltf's glTF reader, for the mods' pictures and models; the game has neither
find_path(CGLTF_INCLUDE_DIR cgltf.h REQUIRED)
target_include_directories(ModLoader PRIVATE ${Stb_INCLUDE_DIR} ${CGLTF_INCLUDE_DIR})
# its C API is the SDK's (src/ModSdk), and it carries the SDK's version, generated with the game's
target_include_directories(
  ModLoader PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../ModSdk ${CMAKE_BINARY_DIR}/include
)
add_dependencies(ModLoader ModSdkVersion)
# The same file name on every platform (ModLoader.dll, ModLoader.so, ModLoader.dylib), next to the game
set_target_properties(
  ModLoader
  PROPERTIES PREFIX ""
             CXX_VISIBILITY_PRESET hidden
             RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin
             LIBRARY_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/bin
)
set_property(TARGET ModLoader PROPERTY FOLDER "ModLoader")
