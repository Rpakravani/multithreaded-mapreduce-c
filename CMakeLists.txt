cmake_minimum_required(VERSION 3.10)
project(multithreaded_mapreduce C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

add_executable(mapreduce src/demo.c src/mapreduce.c)
target_include_directories(mapreduce PRIVATE include)
target_link_libraries(mapreduce PRIVATE Threads::Threads)
