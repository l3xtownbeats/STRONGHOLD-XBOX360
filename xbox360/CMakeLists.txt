cmake_minimum_required(VERSION 3.25)
project(StrongholdHD C)

include(${CMAKE_CURRENT_LIST_DIR}/title-id.cmake)

# Link the real PE32/recompiler/HLE implementation so the production XEX
# has no unresolved runtime symbols. The bootstrap is still dormant: main.c
# does not load Stronghold.exe or dispatch its entry point until the complete
# entry lift, import/SEH coverage and differential gates are closed.
set(STRONGHOLD_SOURCES
  main.c
  pe32_bootstrap.c
  user32_hle.c
  ddraw_hle.c
  pe32_image.c
  pe32_loader.c
  guest_module_registry.c
  recomp_cpu.c
  recomp_call.c
  recomp_dispatch.c
  win32_imports.c
  win32_hle.c
  win32_hle_registry.c
  win32_hle_runtime.c
  clock_hle.c
  win32_seh.c
  win32_seh_dispatch.c
  ../game/mlb_reader.c
  ../game/text_encoding.c
  ../game/mission_text_runtime.c
  ../game/tex_reader.c
  ../game/locale_runtime.c
  ../game/campaign_text.c
  ../game/main_menu_text.c
  ../game/dialog_text.c
  guest_address_space.c
  guest_memory.c
  guest_frame.c
  x87.c
  guest_heap.c
  asset_probe.c
  shbe_decode.c
  tgx_decode.c
  gm1_decode.c
  map_gm1_crosswalk.c
  map_gm1_draw_list.c
  map_gm1_catalog.c
  map_gm1_binding.c
  map_gm1_placement.c
  map_gm1_scene.c
  map_gm1_scene_store.c
  map_gm1_terrain_atlas.c
  baked_atlas_pages.c
  map_decode.c
  map_directory.c
  map_tiles.c
  map_world.c
  map_graph_builder.c
  map_projection.c
  map_render.c
  map_mesh.c
  map_preview_mesh.c
  map_gpu.c
  display_fit.c
  terrain_gpu.c
  terrain_mesh.c
  terrain_xenos.c
  xenos_draw.c
  monotonic_clock.c
  resource_budget.c
  camera.c
  gamepad_state.c
  gamepad_win32_adapter.c
  rts_input.c
  rts_simulation.c
  pad_commands.c
  rts_build_preview.c
  native_gameplay_bridge.c
  control_groups.c
  graph_pathfinder.c
  economy_inventory.c
  build_order_queue.c
  unit_movement.c
  unit_selection.c
  xenia_headless_present.c
  title_data_path.c
  platform_file.c
  third_party/zlib_blast/blast.c
)

# Pinned PCRecomp output is a research artifact until its generated guest-memory
# ABI header/runtime is checked into the production tree. Keep it out of the
# retail XEX by default; enabling it requires the complete generated ABI.
option(STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE
  "Compile the experimental PCRecomp startup slice (not production-ready)" OFF)
set(STRONGHOLD_HAS_GENERATED_STARTUP_SLICE FALSE)
set(STRONGHOLD_EXPERIMENTAL_PCRECOMP_ABI_DIR
  "${CMAKE_CURRENT_LIST_DIR}/../tools/experimental/pcrecomp_abi")
if(STRONGHOLD_ENABLE_EXPERIMENTAL_STARTUP_SLICE)
  foreach(required_file
      stronghold_hd_startup_slice.c
      stronghold_hd_startup_registry.c)
    if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/${required_file}")
      message(FATAL_ERROR
        "Experimental startup slice requested but ${required_file} is missing")
    endif()
  endforeach()
  if(NOT EXISTS "${STRONGHOLD_EXPERIMENTAL_PCRECOMP_ABI_DIR}/recomp_pcrecomp_abi_guestmem.h")
    message(FATAL_ERROR
      "Experimental startup slice requested but the pinned PCRecomp guest-memory ABI header is missing")
  endif()
  list(APPEND STRONGHOLD_SOURCES
    stronghold_hd_startup_slice.c
    stronghold_hd_startup_registry.c)
  set(STRONGHOLD_HAS_GENERATED_STARTUP_SLICE TRUE)
endif()

# The full zero-TODO direct-call closure is generated in a private CI workspace
# and supplied as an external source file. It is linked only into an explicitly
# requested closure-probe XEX; normal production builds remain unchanged.
option(STRONGHOLD_ENABLE_EXPERIMENTAL_FULL_CLOSURE
  "Link the full generated zero-TODO guest-function closure (not runtime-enabled)" OFF)
set(STRONGHOLD_FULL_CLOSURE_SOURCE "" CACHE FILEPATH
  "Absolute path to the generated closure_safe.c source")
set(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE FALSE)
set(STRONGHOLD_FULL_CLOSURE_DIR "")
if(STRONGHOLD_ENABLE_EXPERIMENTAL_FULL_CLOSURE)
  if(NOT STRONGHOLD_FULL_CLOSURE_SOURCE OR
     NOT EXISTS "${STRONGHOLD_FULL_CLOSURE_SOURCE}")
    message(FATAL_ERROR
      "Experimental full closure requested but STRONGHOLD_FULL_CLOSURE_SOURCE is missing")
  endif()
  list(APPEND STRONGHOLD_SOURCES
    "${STRONGHOLD_FULL_CLOSURE_SOURCE}"
    stronghold_hd_full_closure_registry.c)
  get_filename_component(
    STRONGHOLD_FULL_CLOSURE_DIR
    "${STRONGHOLD_FULL_CLOSURE_SOURCE}"
    DIRECTORY)
  set(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE TRUE)
endif()

function(stronghold_enable_experimental_startup_abi target)
  if(STRONGHOLD_HAS_GENERATED_STARTUP_SLICE OR STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    target_include_directories(${target} PRIVATE
      "${CMAKE_CURRENT_LIST_DIR}"
      "${STRONGHOLD_EXPERIMENTAL_PCRECOMP_ABI_DIR}"
      "${STRONGHOLD_FULL_CLOSURE_DIR}")
  endif()
  if(STRONGHOLD_HAS_GENERATED_FULL_CLOSURE)
    target_compile_definitions(${target} PRIVATE STRONGHOLD_HAS_GENERATED_FULL_CLOSURE=1)
  endif()
endfunction()

add_executable(StrongholdHD ${STRONGHOLD_SOURCES})
stronghold_enable_experimental_startup_abi(StrongholdHD)
set_target_properties(StrongholdHD PROPERTIES OUTPUT_NAME "StrongholdHD" C_STANDARD 17 C_EXTENSIONS ON)
target_compile_definitions(StrongholdHD PRIVATE
  STRONGHOLD_XSDK_TARGET=1
  STRONGHOLD_MISSION1_BOOT=1
  STRONGHOLD_ENABLE_EXPERIMENTAL_MAP_DIAMOND_PREVIEW=1
)
if(STRONGHOLD_HAS_GENERATED_STARTUP_SLICE)
  target_compile_definitions(StrongholdHD PRIVATE STRONGHOLD_HAS_GENERATED_STARTUP_SLICE=1)
endif()
target_compile_options(StrongholdHD PRIVATE -Wall -Wextra -Werror)

# GPU timestamps use xsdk_gpu_write_clock(after_work=true), the same hardware
# timestamp path used by Vulkan4Xenon's profiler. It is intentionally opt-in:
# the idle timestamp boundaries perturb normal frame overlap and must be used
# for diagnostics/benchmarks, not as the default retail pacing path.
option(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS
  "Enable serialized Xenos GPU clock samples for performance profiling" OFF)
if(STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS)
  target_sources(StrongholdHD PRIVATE frame_profile.c)
  target_compile_definitions(StrongholdHD PRIVATE
    STRONGHOLD_ENABLE_FRAME_PROFILE=1
    STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS=1)
endif()

# Xenos GPU shaders: one baked SHBE image is uploaded to an Xenos texture.
# The terrain backend consumes a FLOAT3 position plus FLOAT2 UV vertex stream.
# The existing TGX fragment shader samples the baked Xenos terrain/atlas texture.
# Keep the unreferenced terrain shader source out of the generated title header:
# GCC -Wall -Werror diagnoses its static descriptor as unused until runtime wiring lands.
xsdk_add_shaders(StrongholdHD tgx.vert tgx.frag)
xsdk_add_xex(
  StrongholdHD
  TITLE_ID ${STRONGHOLD_TITLE_ID}
  NAME "Stronghold X360 Port"
  VERSION 0.2.0.0
)

# A separate opt-in profiling XEX compiles CPU stage metrics and serialized GPU
# timestamps. Neither profiler is linked into the normal XEX by default.
option(STRONGHOLD_BUILD_PERF_PROFILE
  "Build a separate XEX with diagnostic Xenos GPU timestamps" OFF)
if(STRONGHOLD_BUILD_PERF_PROFILE)
  add_executable(StrongholdHDPerfProfile ${STRONGHOLD_SOURCES} frame_profile.c)
  stronghold_enable_experimental_startup_abi(StrongholdHDPerfProfile)
  set_target_properties(StrongholdHDPerfProfile PROPERTIES
    OUTPUT_NAME "StrongholdHDPerfProfile" C_STANDARD 17 C_EXTENSIONS ON)
  target_compile_options(StrongholdHDPerfProfile PRIVATE -Wall -Wextra -Werror)
  target_compile_definitions(StrongholdHDPerfProfile PRIVATE
    STRONGHOLD_XSDK_TARGET=1
    STRONGHOLD_MISSION1_BOOT=1
    STRONGHOLD_ENABLE_EXPERIMENTAL_MAP_DIAMOND_PREVIEW=1
    STRONGHOLD_ENABLE_FRAME_PROFILE=1
    STRONGHOLD_ENABLE_GPU_FRAME_TIMESTAMPS=1)
  xsdk_add_shaders(StrongholdHDPerfProfile tgx.vert tgx.frag)
  xsdk_add_xex(
    StrongholdHDPerfProfile
    TITLE_ID ${STRONGHOLD_TITLE_ID}
    NAME "Stronghold X360 Performance Profile"
    VERSION 0.1.0.0
  )
endif()

# The primary target itself emits StrongholdHD.xex; no alias/copy target exists.


# Xenia's Linux Vulkan backend does not emulate the Xbox display LUT/vblank path.
# This diagnostic title runs the same Xenos renderer offscreen. The normal FreeBoot
# XEX retains the XSDK hardware display and vblank presentation path.
option(STRONGHOLD_BUILD_XENIA_PROFILE "Build the isolated offscreen Xenia telemetry title" OFF)
if(STRONGHOLD_BUILD_XENIA_PROFILE)
  add_executable(StrongholdXeniaProfile ${STRONGHOLD_SOURCES} frame_profile.c)
  stronghold_enable_experimental_startup_abi(StrongholdXeniaProfile)
  set_target_properties(StrongholdXeniaProfile PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
  target_compile_options(StrongholdXeniaProfile PRIVATE -Wall -Wextra -Werror)
  target_compile_definitions(StrongholdXeniaProfile PRIVATE
    STRONGHOLD_XENIA_PROFILE=1
    STRONGHOLD_DIAGNOSTIC_INPUT=1
    STRONGHOLD_ENABLE_FRAME_PROFILE=1)
  xsdk_add_shaders(StrongholdXeniaProfile tgx.vert tgx.frag)
  xsdk_add_xex(
    StrongholdXeniaProfile
    TITLE_ID ${STRONGHOLD_TITLE_ID}
    NAME "Stronghold Xenia Offscreen Profile"
    VERSION 0.1.0.0
  )
endif()

# K2 displays the offline-baked GM1 atlas. The shared runtime also links the
# bounded GM1/TGX decoders for original asset reads and registry validation;
# the baked SHBE atlas remains the fallback when the live tileset is absent.
option(STRONGHOLD_BUILD_K2 "Build the standalone K2 pre-baked GM1 atlas viewer" OFF)
if(STRONGHOLD_BUILD_K2)
  add_executable(StrongholdK2 ${STRONGHOLD_SOURCES})
  stronghold_enable_experimental_startup_abi(StrongholdK2)
  set_target_properties(StrongholdK2 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
  target_compile_options(StrongholdK2 PRIVATE -Wall -Wextra -Werror)
  target_compile_definitions(StrongholdK2 PRIVATE STRONGHOLD_K2_DEMO_ONLY=1)
  xsdk_add_shaders(StrongholdK2 tgx.vert tgx.frag)
  xsdk_add_xex(
    StrongholdK2
    TITLE_ID ${STRONGHOLD_TITLE_ID}
    NAME "Stronghold K2 Baked GM1 Atlas"
    VERSION 0.1.0.0
  )
endif()

# K3 is a standalone MAP-preview diagnostic. It deliberately avoids assigning
# gameplay semantics to the 1001/1036/1037 sections before G2.
option(STRONGHOLD_BUILD_K3 "Build the standalone K3 MAP preview diagnostic" OFF)
if(STRONGHOLD_BUILD_K3)
  add_executable(StrongholdK3 ${STRONGHOLD_SOURCES})
  stronghold_enable_experimental_startup_abi(StrongholdK3)
  set_target_properties(StrongholdK3 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
  target_compile_options(StrongholdK3 PRIVATE -Wall -Wextra -Werror)
  target_compile_definitions(StrongholdK3 PRIVATE STRONGHOLD_K3_MAP_ONLY=1)
  xsdk_add_shaders(StrongholdK3 tgx.vert tgx.frag)
  xsdk_add_xex(
    StrongholdK3
    TITLE_ID ${STRONGHOLD_TITLE_ID}
    NAME "Stronghold K3 MAP Preview"
    VERSION 0.1.0.0
  )
endif()

# K1 is an isolated headless runtime probe. It is opt-in and never replaces
# the game title or enters the normal release/package target.
option(STRONGHOLD_BUILD_K1 "Build the standalone K1 headless XSDK probe" OFF)
if(STRONGHOLD_BUILD_K1)
  add_executable(StrongholdK1 k1_hello_xenos.c)
  set_target_properties(StrongholdK1 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
  target_compile_options(StrongholdK1 PRIVATE -Wall -Wextra -Werror)
  xsdk_add_xex(
    StrongholdK1
    TITLE_ID ${STRONGHOLD_TITLE_ID}
    NAME "Stronghold K1 Diagnostic"
    VERSION 0.1.0.0
  )
endif()

# K4 is the first-frame/controller milestone. SDL-xenon is built separately
# against the pinned xsdk toolchain and supplied through SDL3_DIR.
option(STRONGHOLD_BUILD_K4 "Build the standalone K4 Xenos frame/gamepad title" OFF)
if(STRONGHOLD_BUILD_K4)
  find_package(SDL3 CONFIG REQUIRED)
  add_executable(StrongholdK4 k4_frame.c gamepad_state.c pad_commands.c camera.c map_projection.c map_tiles.c)
  set_target_properties(StrongholdK4 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
  target_compile_options(StrongholdK4 PRIVATE -Wall -Wextra -Werror)
  target_link_libraries(StrongholdK4 PRIVATE SDL3::SDL3-static)
  xsdk_add_xex(
    StrongholdK4
    TITLE_ID ${STRONGHOLD_TITLE_ID}
    NAME "Stronghold K4 Frame and Gamepad"
    VERSION 0.1.0.0
  )
endif()
