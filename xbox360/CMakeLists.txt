cmake_minimum_required(VERSION 3.25)
project(StrongholdXbox360 C)

include(${CMAKE_CURRENT_LIST_DIR}/title-id.cmake)

add_executable(StrongholdXbox360 main.c asset_probe.c tgx_decode.c gm1_decode.c map_decode.c map_directory.c map_tiles.c third_party/zlib_blast/blast.c)
set_target_properties(StrongholdXbox360 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(StrongholdXbox360 PRIVATE -Wall -Wextra -Werror)

# Xenos GPU shaders: the TGX quad is textured directly from the decoded asset.
xsdk_add_shaders(StrongholdXbox360 tgx.vert tgx.frag)
xsdk_add_xex(
  StrongholdXbox360
  TITLE_ID ${STRONGHOLD_TITLE_ID}
  NAME "Stronghold X360 Port"
  VERSION 0.2.0.0
)

# Aurora and most dashboard file browsers look for default.xex in a title folder.
add_custom_command(TARGET StrongholdXbox360 POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE_DIR:StrongholdXbox360>/StrongholdXbox360.xex"
    "$<TARGET_FILE_DIR:StrongholdXbox360>/default.xex"
  VERBATIM
)
