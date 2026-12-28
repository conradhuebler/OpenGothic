cmake_minimum_required(VERSION 3.16)
project(BarterTest LANGUAGES CXX)

add_executable(BarterTest main.cpp)
target_compile_features(BarterTest PRIVATE cxx_std_20)
target_include_directories(BarterTest PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../../common")

enable_testing()
add_test(NAME barter COMMAND BarterTest)
