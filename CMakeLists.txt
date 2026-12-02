cmake_minimum_required(VERSION 3.10)

project(av_monitor C)

add_library(video_common STATIC
    tests/video_query_func.c
)

target_include_directories(video_common PUBLIC
    include
)

target_compile_options(video_common PRIVATE
    -Wall -Wextra -O2
)

add_executable(video_query
    tests/video_query.c
)

target_link_libraries(video_query PRIVATE
    video_common
)

target_compile_options(video_query PRIVATE
    -Wall
    -Wextra
    -O2
    -Wformat=2
    -Werror=format
)

add_executable(video_capture
    tests/video_capture.c
)

target_link_libraries(video_capture PRIVATE
    video_common
)

target_compile_options(video_capture PRIVATE
    -Wall
    -Wextra
    -O2
    -Wformat=2
    -Werror=format
)
