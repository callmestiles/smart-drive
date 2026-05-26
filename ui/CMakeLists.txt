cmake_minimum_required(VERSION 3.25)

if(POLICY CMP0167)
  cmake_policy(SET CMP0167 OLD)
endif()

set(PROJECT_NAME "RenegadeApplication")
project(${PROJECT_NAME})

# Your SmartDrive installation path
set(CMAKE_PREFIX_PATH "/home/daniel/Documents/smartdrive-install")

# ==========================================
# 1. FETCH CONTENT (CROW)
# ==========================================
include(FetchContent)
FetchContent_Declare(
  Crow
  GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
  GIT_TAG master
)
FetchContent_MakeAvailable(Crow)

# ==========================================
# 2. REQUIRED PACKAGES
# ==========================================
find_package(Boost REQUIRED COMPONENTS system)
find_package(SmartDrive REQUIRED)
find_package(Gorgon REQUIRED)
# Added Threads for Crow's multi-threading on Linux
find_package(Threads REQUIRED) 

# ==========================================
# 3. COMPILER & OUTPUT SETTINGS
# ==========================================
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/Bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_RELEASE ${CMAKE_CURRENT_SOURCE_DIR}/Bin)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_DEBUG ${CMAKE_CURRENT_SOURCE_DIR}/Bin)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ==========================================
# 4. APP 1: GORGON DESKTOP CLIENT
# ==========================================
add_executable(${PROJECT_NAME}
    Source/Main.cpp
    Source/json.hpp
    Source/Application.cpp
    Source/ViewSettings.cpp
)

linkgorgon(${PROJECT_NAME})
target_link_libraries(${PROJECT_NAME} SmartDrive::SmartDrive)

# ==========================================
# 5. APP 2: CROW WEB BRIDGE SERVER
# ==========================================
add_executable(WebBridgeServer Source/server.cpp)
target_link_libraries(WebBridgeServer PRIVATE 
    Crow::Crow 
    SmartDrive::SmartDrive 
    Threads::Threads 
)

# ==========================================
# 6. INSTALLATION & RESOURCE COPYING
# ==========================================
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)

# Copies single files during the CMake configuration step
configure_file(${CMAKE_SOURCE_DIR}/Resource/camera.png ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/camera.png COPYONLY)

# Copies directories every time you build
add_custom_target(copy-runtime-files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Resource/Garbage ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Garbage
)

add_dependencies(${PROJECT_NAME} copy-runtime-files)