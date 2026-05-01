cmake_minimum_required(VERSION 3.25)

set(PROJECT_NAME "RenegadeApplication")

project(${PROJECT_NAME})

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/Bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_CURRENT_SOURCE_DIR}/Bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_CURRENT_SOURCE_DIR}/Bin)

find_package(Gorgon REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(${PROJECT_NAME}
    Source/Main.cpp
    Source/json.hpp
    Source/Application.cpp
    Source/ViewSettings.cpp
)

linkgorgon(${PROJECT_NAME})

install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)

add_custom_target(copy-runtime-files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Resource/Garbage ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Garbage)
    configure_file(${CMAKE_SOURCE_DIR}/Resource/camera.png ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/camera.png COPYONLY)

add_dependencies(${PROJECT_NAME} copy-runtime-files)