cmake_minimum_required(VERSION 3.25)

if(POLICY CMP0167)
  cmake_policy(SET CMP0167 OLD)
endif()

set(PROJECT_NAME "RenegadeApplication")
project(${PROJECT_NAME})

# [CHANGE 1] Point to the new OmniPlexus installation folder
set(CMAKE_PREFIX_PATH "/home/daniel/Documents/opx-install")

# [CHANGE 2] Force the include path globally so VS Code's Clangd doesn't throw errors
include_directories("/home/daniel/Documents/opx-install/include")

# [CHANGE 3] Force compile commands generation for VS Code
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Boost REQUIRED COMPONENTS system)
# [CHANGE 4] Use the new OmniPlexus package name
find_package(OmniPlexus REQUIRED)
find_package(Gorgon REQUIRED)
find_package(Threads REQUIRED) 

# ==========================================
# 1. FETCH CONTENT (CROW) - NOW LOCAL
# ==========================================
add_subdirectory("/home/daniel/Documents/Crow" "${CMAKE_CURRENT_BINARY_DIR}/Crow")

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
    Source/DynamicUIBuilder.cpp
)

linkgorgon(${PROJECT_NAME})
# [CHANGE 5] Link the new OmniPlexus library (No PRIVATE keyword to match Gorgon's style)
target_link_libraries(${PROJECT_NAME} OmniPlexus::OmniPlexus)

# ==========================================
# 5. APP 2: CROW WEB BRIDGE SERVER
# ==========================================
add_executable(WebBridgeServer Source/server.cpp)
# [CHANGE 6] Link the new OmniPlexus library here as well
target_link_libraries(WebBridgeServer PRIVATE 
    Crow::Crow 
    OmniPlexus::OmniPlexus 
    Threads::Threads 
)

# ==========================================
# 6. INSTALLATION & RESOURCE COPYING
# ==========================================
install(TARGETS ${PROJECT_NAME} RUNTIME DESTINATION bin)

configure_file(${CMAKE_SOURCE_DIR}/Resource/camera.png ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/camera.png COPYONLY)

add_custom_target(copy-runtime-files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/Resource/Garbage ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Garbage)

add_dependencies(${PROJECT_NAME} copy-runtime-files)