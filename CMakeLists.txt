cmake_minimum_required(VERSION 3.21)
project(letris CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# set(CMAKE_C_STANDARD 99)

# Adding Raylib
include(FetchContent)
set(FETCHCONTENT_QUIET FALSE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE) # don't build the supplied examples
set(BUILD_GAMES    OFF CACHE BOOL "" FORCE) # don't build the supplied example games

FetchContent_Declare(
    raylib
    GIT_REPOSITORY "https://github.com/raysan5/raylib.git"
    GIT_TAG "5.0"
    GIT_PROGRESS TRUE
)

FetchContent_MakeAvailable(raylib)
# nlohmann/json comes from Conan (see build.bat), shared with the AccelByte SDK.
find_package(nlohmann_json CONFIG REQUIRED)

# AccelByte C++ SDK (https://github.com/AccelByte/accelbyte-cpp-sdk), only the modules Letris needs.
set(AB_SDK_DIR "${CMAKE_CURRENT_LIST_DIR}/../sdk/cpp" CACHE PATH "Path to an accelbyte-cpp-sdk checkout")
set(AB_SERVICES "Iam;LoginQueue;Leaderboard;CloudSave;Social" CACHE STRING "" FORCE)
set(AB_BUILD_WRAPPERS ON CACHE BOOL "" FORCE)
set(AB_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(AB_BUILD_SERVICE_CHECKS OFF CACHE BOOL "" FORCE)
set(AB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(AB_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(${AB_SDK_DIR} ${CMAKE_BINARY_DIR}/sdk)

# Adding our source files
file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp") # Define PROJECT_SOURCES as a list of all source files
set(PROJECT_INCLUDE "${CMAKE_CURRENT_LIST_DIR}/src/") # Define PROJECT_INCLUDE to be the path to the include directory of the project

# Declaring our executable
add_executable(${PROJECT_NAME} ${SOURCE_FILES} letris.rc)
target_sources(${PROJECT_NAME} PRIVATE ${PROJECT_SOURCES})
target_include_directories(${PROJECT_NAME} PRIVATE ${PROJECT_INCLUDE})
target_link_libraries(${PROJECT_NAME} PRIVATE raylib nlohmann_json::nlohmann_json
    accelbyte_sdk_wrappers_iam accelbyte_sdk_leaderboard accelbyte_sdk_cloudsave accelbyte_sdk_social)
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /bigobj)
endif()

# Setting ASSETS_PATH
target_compile_definitions(${PROJECT_NAME} PUBLIC ASSETS_PATH="${CMAKE_CURRENT_LIST_DIR}/assets/") # Set the asset path macro to the absolute path on the dev machine
#target_compile_definitions(${PROJECT_NAME} PUBLIC ASSETS_PATH="./assets/") # Set the asset path macro in release mode to a relative path that assumes the assets folder is in the same directory as the game executable

# Optional console check of the SDK parts, no window needed: cmake -DLETRIS_SMOKE=ON
option(LETRIS_SMOKE "Build the console smoke test" OFF)
if(LETRIS_SMOKE)
    add_executable(letris_smoke tools/smoke.cpp src/AccelByteClient.cpp)
    target_include_directories(letris_smoke PRIVATE src)
    target_link_libraries(letris_smoke PRIVATE nlohmann_json::nlohmann_json
        accelbyte_sdk_wrappers_iam accelbyte_sdk_leaderboard accelbyte_sdk_cloudsave accelbyte_sdk_social)
    if(MSVC)
        target_compile_options(letris_smoke PRIVATE /utf-8 /bigobj)
    endif()
endif()
