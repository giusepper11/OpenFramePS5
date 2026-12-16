cmake_minimum_required(VERSION 3.21)
project(OpenFrameConsumer LANGUAGES CXX)

find_package(OpenFrame CONFIG REQUIRED)
add_executable(consumer main.cpp)
target_compile_features(consumer PRIVATE cxx_std_11)
target_link_libraries(consumer PRIVATE OpenFrame::openframe)

enable_testing()
add_test(NAME installed_sdk COMMAND consumer)
