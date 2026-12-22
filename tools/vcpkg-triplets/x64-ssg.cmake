# Everything static, with one shared static C runtime, so a Windows update cannot change maths under a replay.
set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE static)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_BUILD_TYPE release)   # our debug preset links these too; it uses the same runtime

# These only exist as ready-made DLLs. They are used through C-style interfaces, so runtimes may differ.
if(PORT MATCHES "^(shader-slang|directx-dxc|directx12-agility)$")
  set(VCPKG_CRT_LINKAGE dynamic)
  set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()
if(PORT STREQUAL "directx12-agility")
  unset(VCPKG_BUILD_TYPE)       # its debug layer is only in the debug half
endif()
