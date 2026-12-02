cmake_minimum_required(VERSION 3.10)

project(av_monitor C)

add_executable(video_query
    tests/video_query.c
    tests/video_query_func.c
)

target_include_directories(video_query PRIVATE
    include
)

target_compile_options(video_query PRIVATE
    -Wall
    -Wextra
    -O2
)

add_executable(video_capture
    tests/video_capture.c
    tests/video_query_func.c
)

target_include_directories(video_capture PRIVATE
    include
)

target_compile_options(video_capture PRIVATE
    -Wall -Wextra -O2
)
