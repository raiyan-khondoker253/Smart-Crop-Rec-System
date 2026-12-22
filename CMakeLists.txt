cmake_minimum_required(VERSION 3.16)
project(SmartCropExtended LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Homebrew (Apple Silicon: /opt/homebrew, Intel: /usr/local)
if(APPLE)
  list(APPEND CMAKE_PREFIX_PATH /opt/homebrew /usr/local)
endif()

find_package(CURL REQUIRED)
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
  pkg_check_modules(SODIUM QUIET IMPORTED_TARGET libsodium)
endif()
if(NOT SODIUM_FOUND)
  find_path(SODIUM_INCLUDE_DIR sodium.h REQUIRED)
  find_library(SODIUM_LIBRARY NAMES sodium REQUIRED)
endif()
find_package(nlohmann_json 3.2 QUIET)
if(NOT nlohmann_json_FOUND)
  find_path(NLOHMANN_INCLUDE_DIR nlohmann/json.hpp REQUIRED)
endif()

function(scrs_link target)
  target_link_libraries(${target} PRIVATE CURL::libcurl)
  if(SODIUM_FOUND)
    target_link_libraries(${target} PRIVATE PkgConfig::SODIUM)
  else()
    target_include_directories(${target} PRIVATE ${SODIUM_INCLUDE_DIR})
    target_link_libraries(${target} PRIVATE ${SODIUM_LIBRARY})
  endif()
  if(nlohmann_json_FOUND)
    target_link_libraries(${target} PRIVATE nlohmann_json::nlohmann_json)
  else()
    target_include_directories(${target} PRIVATE ${NLOHMANN_INCLUDE_DIR})
  endif()
  target_compile_options(${target} PRIVATE -Wall -Wextra)
endfunction()

# Original application sources (unchanged files plus the integrated main.cpp / AIService.cpp)
set(CORE_SOURCES
  AuthManager.cpp UserRepository.cpp PasswordHasher.cpp CropManager.cpp
  RecommendationEngine.cpp HistoryManager.cpp FavoritesManager.cpp
  AIService.cpp knowledge/KnowledgeRetriever.cpp)

# Smart Agriculture Platform modules
set(PLATFORM_SOURCES
  platform/core/Core.cpp
  platform/knowledge/KnowledgeBase.cpp
  platform/modules/Advisors.cpp
  platform/modules/Market.cpp
  platform/modules/Planners.cpp
  platform/modules/Reminders.cpp
  platform/ai/PlatformAIContext.cpp
  platform/ui/PlatformMenus.cpp)

add_library(scrs_platform STATIC ${PLATFORM_SOURCES})
scrs_link(scrs_platform)

add_executable(SmartCrop main.cpp ${CORE_SOURCES})
target_link_libraries(SmartCrop PRIVATE scrs_platform)
scrs_link(SmartCrop)

add_executable(AdminSetup AdminSetup.cpp AuthManager.cpp UserRepository.cpp PasswordHasher.cpp)
scrs_link(AdminSetup)

add_executable(ImportCrops ImportCrops.cpp CropManager.cpp)
scrs_link(ImportCrops)

# Unit and integration tests
enable_testing()
add_executable(platform_tests tests/platform_tests.cpp ${CORE_SOURCES})
target_link_libraries(platform_tests PRIVATE scrs_platform)
scrs_link(platform_tests)
add_test(NAME platform_tests COMMAND platform_tests WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
