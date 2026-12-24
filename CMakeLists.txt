cmake_minimum_required(VERSION 3.20)  
project(claude_snow VERSION 1.0.0 LANGUAGES CXX)  
  
set(CMAKE_CXX_STANDARD 20)  
set(CMAKE_CXX_STANDARD_REQUIRED ON)  
set(CMAKE_CXX_EXTENSIONS OFF)  
  
include(FetchContent)  
  
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)  
set(BUILD_GAMES OFF CACHE BOOL "" FORCE)  
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)  
  
FetchContent_Declare(  
raylib  
GIT_REPOSITORY https://github.com/raysan5/raylib.git  
GIT_TAG 5.5  
GIT_SHALLOW TRUE  
)  
FetchContent_MakeAvailable(raylib)  
  
add_executable(claude_snow src/main.cpp)  
target_link_libraries(claude_snow PRIVATE raylib)  
  
if(WIN32)  
if(MSVC)  
target_link_options(claude_snow PRIVATE /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup)  
else()  
target_link_options(claude_snow PRIVATE -mwindows)  
endif()  
elseif(APPLE)  
set_target_properties(claude_snow PROPERTIES  
MACOSX_BUNDLE TRUE  
MACOSX_BUNDLE_BUNDLE_NAME "ClaudeSnow"  
MACOSX_BUNDLE_GUI_IDENTIFIER "com.claudesnow.app"  
MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"  
MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"  
)  
endif()  
  
install(TARGETS claude_snow  
RUNTIME DESTINATION bin  
BUNDLE DESTINATION .  
)  
  
set(CPACK_PACKAGE_NAME "claude-snow")  
set(CPACK_PACKAGE_VENDOR "ClaudeSnow")  
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Interactive holiday snow and snowman physics sandbox")  
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")  
set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Maintainer <maintainer@example.com>")  
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)  
set(CPACK_NSIS_DISPLAY_NAME "Claude Snow")  
set(CPACK_NSIS_PACKAGE_NAME "Claude Snow")  
  
include(CPack)
