cmake_minimum_required(VERSION 3.10)
project(MapReduce C)
set(CMAKE_C_COMPILER clang)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
include_directories(src)
include_directories(include)

add_executable(
  mapreduce
  src/main.c
  src/mapreduce.c
  src/map_and_reduce.c
  src/free_output.c
  src/test.c
  src/partition.c
  src/number_of_mappers_reducers.c
  src/single_map.c
  src/single_reduce.c)
