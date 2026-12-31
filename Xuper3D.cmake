# xuper3d | Pure-C11 Cross-API 3D Engine & Shader Compiler Attach Module | 2026-12-31
# @link: https://shezw.com | @author: shezw | @email: hello@shezw.com

if(APPLE)
  enable_language(OBJC)
endif()

function(xuper3d_attach target)
  set(x3d "${CMAKE_CURRENT_FUNCTION_LIST_DIR}")

  set(_x3d_metal_def OFF)
  set(_x3d_vulkan_def OFF)
  set(_x3d_gles_def OFF)
  set(_x3d_gl_def OFF)

  if(APPLE)
    set(_x3d_metal_def ON)
    set(_x3d_gl_def ON)
    set(_x3d_vulkan_def ON)
  elseif(UNIX AND NOT ESP_PLATFORM)
    set(_x3d_vulkan_def ON)
    set(_x3d_gles_def ON)
    if(NOT ANDROID)
      set(_x3d_gl_def ON)
    endif()
  elseif(WIN32)
    set(_x3d_vulkan_def ON)
    set(_x3d_gl_def ON)
  endif()

  option(X3D_ENABLE_METAL  "Enable xuper3d native Metal backend" ${_x3d_metal_def})
  option(X3D_ENABLE_VULKAN "Enable xuper3d native Vulkan 1.1+ backend" ${_x3d_vulkan_def})
  option(X3D_ENABLE_GLES   "Enable xuper3d native EGL + OpenGL ES 3.0+ backend" ${_x3d_gles_def})
  option(X3D_ENABLE_GL     "Enable xuper3d Desktop OpenGL 3.3/4.1 Core backend" ${_x3d_gl_def})

  set(x3d_sources
    "${x3d}/src/common/x3d_common.c"
    "${x3d}/src/common/x3d_rhi_dispatch.c"
    "${x3d}/src/compiler/x3d_compiler.c"
    "${x3d}/src/compiler/x3d_ir.c"
    "${x3d}/src/compiler/x3d_validate.c"
    "${x3d}/src/compiler/x3d_reflect.c"
    "${x3d}/src/compiler/glsl_pp.c"
    "${x3d}/src/compiler/glsl_frontend.c"
    "${x3d}/src/compiler/wgsl_frontend.c"
    "${x3d}/src/compiler/emit_msl.c"
    "${x3d}/src/compiler/emit_spirv.c"
    "${x3d}/src/compiler/spirv_verify.c"
    "${x3d}/src/compiler/emit_glsl.c"
    "${x3d}/src/gles/x3d_gles_ctx.c"
    "${x3d}/src/gles/x3d_gles_pixels.c"
    "${x3d}/src/gles/x3d_gles_draw.c"
  )

  if(APPLE AND X3D_ENABLE_METAL)
    list(APPEND x3d_sources "${x3d}/src/backend/metal/x3d_metal.m")
    set_source_files_properties("${x3d}/src/backend/metal/x3d_metal.m" PROPERTIES
      COMPILE_OPTIONS "-fobjc-arc;-Wno-pedantic"
    )
  endif()

  if(X3D_ENABLE_VULKAN)
    list(APPEND x3d_sources "${x3d}/src/backend/vulkan/x3d_vulkan.c")
  endif()

  if(X3D_ENABLE_GLES)
    list(APPEND x3d_sources "${x3d}/src/backend/gles/x3d_gles_rhi.c")
  endif()

  if(X3D_ENABLE_GL)
    list(APPEND x3d_sources "${x3d}/src/backend/gl/x3d_gl_core.c")
  endif()

  add_library(xuper3d_core STATIC ${x3d_sources})
  set_target_properties(xuper3d_core PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON)
  if(NOT ESP_PLATFORM)
    set_target_properties(xuper3d_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
  endif()
  target_include_directories(xuper3d_core
    PUBLIC "${x3d}/include"
    PRIVATE "${x3d}/src"
  )
  target_compile_definitions(xuper3d_core PUBLIC
    X3D_ENABLE_METAL=$<BOOL:${X3D_ENABLE_METAL}>
    X3D_ENABLE_VULKAN=$<BOOL:${X3D_ENABLE_VULKAN}>
    X3D_ENABLE_GLES=$<BOOL:${X3D_ENABLE_GLES}>
    X3D_ENABLE_GL=$<BOOL:${X3D_ENABLE_GL}>
  )
  target_compile_options(xuper3d_core PRIVATE -Wall -Wextra -Werror)

  if(APPLE AND X3D_ENABLE_METAL)
    target_link_libraries(xuper3d_core PUBLIC
      "-framework Metal"
      "-framework Foundation"
      "-framework QuartzCore"
      "-framework IOSurface"
    )
  endif()
  if(APPLE AND X3D_ENABLE_GL)
    target_link_libraries(xuper3d_core PUBLIC "-framework OpenGL")
  elseif(UNIX AND (X3D_ENABLE_VULKAN OR X3D_ENABLE_GLES OR X3D_ENABLE_GL))
    target_link_libraries(xuper3d_core PUBLIC ${CMAKE_DL_LIBS} m)
  endif()

  get_target_property(_x3d_tgt_type ${target} TYPE)
  if(_x3d_tgt_type STREQUAL "INTERFACE_LIBRARY")
    target_link_libraries(${target} INTERFACE xuper3d_core)
  else()
    target_link_libraries(${target} PUBLIC xuper3d_core)
  endif()
endfunction()
