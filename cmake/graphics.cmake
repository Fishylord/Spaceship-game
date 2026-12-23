# The windowed game: Direct3D 12 through NVRHI, Slang shaders, Dear ImGui panels.
find_package(nvrhi CONFIG REQUIRED)
find_package(directx-headers CONFIG REQUIRED)
find_package(directx12-agility CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(PNG REQUIRED)
find_package(RmlUi CONFIG REQUIRED)

set(installed "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}")
add_library(slang_api SHARED IMPORTED)
set_target_properties(slang_api PROPERTIES IMPORTED_IMPLIB "${installed}/lib/slang.lib" IMPORTED_LOCATION "${installed}/bin/slang.dll" INTERFACE_INCLUDE_DIRECTORIES "${installed}/include")

ssg_library(engine)   # reads snapshots and published values; never writes simulation state
target_link_libraries(engine PUBLIC access nvrhi imgui::imgui PRIVATE nvrhi_d3d12 Microsoft::DirectX-Headers Microsoft::DirectX-Guids slang_api PNG::PNG RmlUi::RmlUi d3d12 dxgi dwmapi ole32 avrt mfplat mfreadwrite mfuuid)

add_executable(game WIN32 game/main.cpp)
target_link_libraries(game PRIVATE engine)
target_link_options(game PRIVATE /ENTRY:mainCRTStartup)  # a normal main() without a console window

# Slang, the DXIL compiler and the Direct3D 12 runtime are separate files that must sit beside the program.
set(copied "${CMAKE_BINARY_DIR}/runtime.stamp")
add_custom_command(OUTPUT ${copied}
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${installed}/bin/slang.dll" "${installed}/bin/slang-compiler.dll" "${installed}/bin/slang-glslang.dll" "${installed}/bin/slang-rt.dll"
          "${installed}/bin/dxcompiler.dll" "${installed}/bin/dxil.dll" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}"
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${installed}/bin/slang-standard-module-2026.24.2" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/slang-standard-module-2026.24.2"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/D3D12"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different "${installed}/bin/D3D12Core.dll" "${installed}/debug/bin/d3d12SDKLayers.dll" "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/D3D12"
  COMMAND ${CMAKE_COMMAND} -E touch ${copied}
  DEPENDS "${installed}/bin/slang.dll" "${installed}/bin/dxcompiler.dll" "${installed}/bin/D3D12Core.dll")
add_custom_target(runtime_files DEPENDS ${copied})
add_dependencies(game runtime_files)
