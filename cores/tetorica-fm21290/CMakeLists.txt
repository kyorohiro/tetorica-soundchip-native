cmake_minimum_required(VERSION 3.20)
project(tetorica_fm21290 LANGUAGES CXX)

add_library(tetorica_native_fm21290 STATIC fm21290.cpp)
add_library(tetorica::fm21290 ALIAS tetorica_native_fm21290)
target_compile_features(tetorica_native_fm21290 PUBLIC cxx_std_17)
target_include_directories(tetorica_native_fm21290 PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
