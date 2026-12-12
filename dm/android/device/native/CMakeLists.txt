# Command-line helpers for the on-device preparation: SPIR-V optimizer/validator, a launcher for the embedded CPython,
# a wrapper around the shader translator library, and the texture deswizzle library. Built standalone (see
# build_native.sh); the outputs are packaged as lib*.so so Android extracts them next to the app's other native
# libraries, the only place app-supplied executables may run from.
cmake_minimum_required(VERSION 3.22)
project(dm_device_native LANGUAGES C CXX)

set(DM_DIR "${CMAKE_CURRENT_LIST_DIR}/../../..")
get_filename_component(DM_DIR "${DM_DIR}" ABSOLUTE)

# Vendored SPIRV-Tools optimizer + validator library (static, -g0, -fno-rtti).
add_subdirectory("${DM_DIR}/third_party/spirv-tools" spirv-tools)

add_executable(spirv_opt_exec spirv_opt_main.cpp)
add_executable(spirv_val_exec spirv_val_main.cpp)
foreach(t spirv_opt_exec spirv_val_exec)
  target_link_libraries(${t} PRIVATE dm_spirv_opt)
  target_compile_features(${t} PRIVATE cxx_std_17)
  target_compile_options(${t} PRIVATE -O2 -g0 -Wall -Wextra)
  set_target_properties(${t} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endforeach()

add_executable(dmsh_xlate_exec dmsh_xlate_wrapper.c)
target_compile_options(dmsh_xlate_exec PRIVATE -O2 -Wall -Wextra -Werror)
target_link_libraries(dmsh_xlate_exec PRIVATE dl)

# Needs the Python headers and libpython3.14.so of the prepared runtime (DM_PYTHON_PREFIX).
if(DM_PYTHON_PREFIX)
  add_executable(python_exec python_launcher.c)
  target_include_directories(python_exec PRIVATE "${DM_PYTHON_PREFIX}/include/python3.14")
  target_compile_options(python_exec PRIVATE -O2 -Wall -Wextra -Werror)
  target_link_directories(python_exec PRIVATE "${DM_PYTHON_PREFIX}/lib")
  target_link_libraries(python_exec PRIVATE python3.14 dl)
  target_link_options(python_exec PRIVATE "-Wl,-rpath,$ORIGIN")
endif()

if(ANDROID)
  # PIE executables that merely carry a lib*.so name so the package installer extracts them.
  foreach(t spirv_opt_exec spirv_val_exec dmsh_xlate_exec python_exec)
    if(TARGET ${t})
      set_target_properties(${t} PROPERTIES PREFIX "" SUFFIX "" OUTPUT_NAME "lib${t}.so")
      target_link_options(${t} PRIVATE -pie -s -Wl,-z,max-page-size=16384 -Wl,--no-undefined)
    endif()
  endforeach()
  target_link_options(spirv_opt_exec PRIVATE -static-libstdc++)
  target_link_options(spirv_val_exec PRIVATE -static-libstdc++)

  add_library(deswizzle SHARED
    "${DM_DIR}/gfx/tex/nvn_deswizzle.c"
    "${DM_DIR}/gfx/nvn/nvn_tex.c")
  target_include_directories(deswizzle PRIVATE "${DM_DIR}/gfx/nvn" "${DM_DIR}/gfx/tex")
  target_compile_options(deswizzle PRIVATE -O2 -g0 -Wall)
  target_link_options(deswizzle PRIVATE -s -Wl,-z,max-page-size=16384 -Wl,--no-undefined)
  set_target_properties(deswizzle PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()
