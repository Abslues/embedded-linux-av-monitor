cmake_minimum_required(VERSION 3.10)

project(av_monitor C)

add_library(video_common STATIC
    tests/video_query_func.c
)

target_include_directories(video_common PUBLIC
    include
)

target_compile_options(video_common PRIVATE
    -Wall
    -Wextra
    -O2
    -Wformat=2
    -Werror=format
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
add_library(video_capture_lib STATIC
    src/video_capture_func.c
)

target_include_directories(video_capture_lib PUBLIC
    include
)

target_link_libraries(video_capture_lib PRIVATE
    video_common
)

target_compile_options(video_capture_lib PRIVATE
    -Wall 
    -Wextra 
    -O2
    -Wformat=2
    -Werror=format
)

add_executable(video_capture_test
    tests/video_capture_test.c
)

target_link_libraries(video_capture_test PRIVATE
    video_capture_lib
)

target_compile_options(video_capture_test PRIVATE
    -Wall 
    -Wextra 
    -O2
    -Wformat=2
    -Werror=format
)

find_package(Threads REQUIRED)

add_executable(mutex_test
    tests/mutex_test.c
)

target_link_libraries(mutex_test PRIVATE
    Threads::Threads
)

target_compile_options(mutex_test PRIVATE
    -Wall 
    -Wextra 
    -O2
    -Wformat=2
    -Werror=format
)

add_executable(thread_test
    tests/thread_test.c
)

target_link_libraries(thread_test PRIVATE
    Threads::Threads
)

target_compile_options(thread_test PRIVATE
    -Wall 
    -Wextra 
    -O2
    -Wformat=2
    -Werror=format
)

add_executable(video_pipeline_test
    tests/video_pipeline_test.c
    src/frame_queue.c
)

target_include_directories(video_pipeline_test PRIVATE
    include
)

target_link_libraries(video_pipeline_test PRIVATE
    Threads::Threads
    video_capture_lib
    video_common
    network_common 
)

target_compile_options(video_pipeline_test PRIVATE
    -Wall
    -Wextra
    -O2
    -Wformat=2
    -Werror=format
)

add_executable(tcp_server_test
    tests/tcp_server_test.c
)

target_compile_options(tcp_server_test PRIVATE
    -Wall
    -Wextra
    -O2
    -Wformat=2
    -Werror=format
)

add_executable(http_server_test
    tests/http_server_test.c
)

target_compile_options(http_server_test PRIVATE
    -Wall
    -Wextra
    -O2
    -Wformat=2
    -Werror=format
)

add_library(network_common STATIC
    src/network.c
)

target_include_directories(network_common PUBLIC
    include
)

target_compile_options(network_common PRIVATE
    -Wall
    -Wextra
    -O2
    -Wformat=2
    -Werror=format
)