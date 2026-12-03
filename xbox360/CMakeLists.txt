cmake_minimum_required(VERSION 3.25)
project(StrongholdXbox360 C)

add_executable(StrongholdXbox360 main.c)
set_target_properties(StrongholdXbox360 PROPERTIES C_STANDARD 17 C_EXTENSIONS ON)
target_compile_options(StrongholdXbox360 PRIVATE -Wall -Wextra -Werror)
xsdk_add_xex(StrongholdXbox360)
