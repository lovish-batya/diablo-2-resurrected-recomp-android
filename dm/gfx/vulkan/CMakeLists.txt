cmake_minimum_required(VERSION 3.22)
project(dm_vulkan LANGUAGES C CXX)
set(E ${CMAKE_CURRENT_SOURCE_DIR}/engine)
add_library(dm_vulkan_engine STATIC
 ${E}/xbg_game.cpp ${E}/xbg_warm_list.cpp ${E}/xbg_shader_key.c ${E}/xbg_command_clone.c
 ${E}/xbg_draw_plan.c ${E}/xbg_vertex.c ${E}/xbg_quad.c ${E}/xbg_stages.cpp
 ${E}/xbg_clear.cpp ${E}/xbg_blit.cpp ${E}/xbg_texture.c ${E}/xbg_depth.c
 ${E}/xbg_framebuffer.c ${E}/xbg_vulkan.cpp ${E}/xbg_nvn.cpp ${E}/xbg_sampler.cpp ${E}/xbg_spirv_quad.cpp ${E}/xbg_spirv_warp.cpp ${E}/xbg_spirv_ldc.cpp ${E}/xbg_spirv_temps.cpp ${E}/xbg_spirv_raster.cpp ${E}/xbg_spirv_dispatch.cpp)
target_include_directories(dm_vulkan_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ../nvn/include)
target_compile_features(dm_vulkan_engine PUBLIC cxx_std_17)
target_compile_definitions(dm_vulkan_engine PRIVATE $<$<CONFIG:Debug>:XBG_COMPUTE_CREATE_DIAGNOSTIC=1>)
target_compile_definitions(dm_vulkan_engine PRIVATE $<$<CONFIG:Debug>:XBG_IMAGE_SLAB_DIAGNOSTIC=1>)
target_compile_definitions(dm_vulkan_engine PRIVATE $<$<CONFIG:Debug>:XBG_WHOLE_UPLOAD_DIAGNOSTIC=1>)
target_compile_options(dm_vulkan_engine PRIVATE -O2 -fno-strict-aliasing -Wall -Wextra -Wno-missing-field-initializers -Wno-format)
set_source_files_properties(${E}/xbg_texture.c PROPERTIES COMPILE_OPTIONS -fsigned-char)
set_target_properties(dm_vulkan_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(dm_vulkan_engine PUBLIC vulkan log)
# Only the separately packaged Debug testprobe can compile this experiment.
# Runtime also requires the exact testprobe process and an explicit request
# (the optional marker only seeds the request before an applied setting).
if(DM_TESTPROBE_LAUNCH)
  if(NOT ANDROID OR NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    message(FATAL_ERROR "FSR testprobe requires an Android Debug build")
  endif()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    set(FSR_HOST darwin-x86_64)
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    set(FSR_HOST linux-x86_64)
  elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    set(FSR_HOST windows-x86_64)
  else()
    message(FATAL_ERROR "Unsupported shader compiler host for FSR testprobe")
  endif()
  find_program(FSR_GLSLC glslc HINTS "${CMAKE_ANDROID_NDK}/shader-tools/${FSR_HOST}" NO_DEFAULT_PATH REQUIRED)
  set(FSR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/fsr1")
  set(FSR_SPV "${CMAKE_CURRENT_BINARY_DIR}/xbg_fsr_spv.h")
  add_custom_command(OUTPUT "${FSR_SPV}"
    COMMAND "${Python3_EXECUTABLE}" "${E}/gen_fsr_spv.py" "${FSR_GLSLC}" "${FSR_DIR}" "${FSR_SPV}"
    DEPENDS "${E}/gen_fsr_spv.py" "${FSR_DIR}/easu.comp" "${FSR_DIR}/rcas.comp"
            "${FSR_DIR}/prototype_float/easu.comp" "${FSR_DIR}/prototype_float/rcas.comp"
            "${FSR_DIR}/ffx_a.h" "${FSR_DIR}/ffx_fsr1.h"
    VERBATIM)
  target_sources(dm_vulkan_engine PRIVATE "${E}/xbg_fsr_probe.cpp" "${FSR_DIR}/constants.cpp" "${FSR_SPV}")
  target_include_directories(dm_vulkan_engine PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
  target_compile_definitions(dm_vulkan_engine PRIVATE XBG_FSR_TESTPROBE=1 XBG_VCACHE_TESTPROBE=1)
endif()
# 宿主工程先加入了 SPIRV-Tools（dm_spirv_opt，安卓）时，Adreno 750 的辅助函数内联才编进来（gfx-inline）。
# Adreno 750 helper inlining (gfx-inline) is built in only when the host project added SPIRV-Tools first (dm_spirv_opt, Android).
if(TARGET dm_spirv_opt)
  target_link_libraries(dm_vulkan_engine PRIVATE dm_spirv_opt)
  target_compile_definitions(dm_vulkan_engine PRIVATE XBG_HAVE_SPIRV_OPT=1)
endif()
# nvn_vk.c is compiled in dmcore (host compatibility flags); engine deliberately
# reuses dmcore's nvn_tex.c / nvn_deswizzle.c rather than duplicate definitions.
