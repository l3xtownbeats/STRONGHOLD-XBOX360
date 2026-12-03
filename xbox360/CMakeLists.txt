cmake_minimum_required(VERSION 3.25)
project(StrongholdXbox360 C)

add_executable(StrongholdXbox360 main.c asset_probe.c tgx_decode.c)
set_target_properties(StrongholdXbox360 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(StrongholdXbox360 PRIVATE -Wall -Wextra -Werror)

# Xenos GPU shaders: the TGX quad is textured directly from the decoded asset.
xsdk_add_shaders(StrongholdXbox360 tgx.vert tgx.frag)
xsdk_add_xex(
  StrongholdXbox360
  TITLE_ID 0x53545250
  NAME "Stronghold X360 Port"
  VERSION 0.2.0.0
)
