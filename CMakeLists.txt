cmake_minimum_required(VERSION 3.20)
project(dicom_gateway VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compiler-specific options
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

# Find required packages
find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)

# DCMTK
find_package(dcmtk REQUIRED)
if(NOT dcmtk_FOUND)
    message(FATAL_ERROR "DCMTK not found. Please install DCMTK development package.")
endif()

# FFmpeg
pkg_check_modules(FFMPEG REQUIRED libavcodec libavformat libavutil libswscale)
if(NOT FFMPEG_FOUND)
    message(FATAL_ERROR "FFmpeg not found. Please install FFmpeg development packages.")
endif()

# GoogleTest
include(FetchContent)
FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    EXCLUDE_FROM_ALL
)
FetchContent_MakeAvailable(googletest)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/src)
include_directories(${DCMTK_INCLUDE_DIRS})
include_directories(${FFMPEG_INCLUDE_DIRS})

# Add definitions
add_definitions(${DCMTK_DEFINITIONS})
add_definitions(${FFMPEG_CFLAGS_OTHER})

# Source files
set(SOURCES
    src/main.cpp
    src/dicom/DicomClient.cpp
    src/dicom/DicomServer.cpp
    src/dicom/DicomToolkitAdapter.cpp
    src/pacs/OrthancConnector.cpp
    src/processing/StudyRouter.cpp
    src/processing/ValidationRules.cpp
    src/media/FfmpegTranscoder.cpp
    src/networking/ClientServerSession.cpp
)

set(HEADERS
    src/dicom/DicomClient.h
    src/dicom/DicomServer.h
    src/dicom/DicomToolkitAdapter.h
    src/pacs/OrthancConnector.h
    src/processing/StudyRouter.h
    src/processing/ValidationRules.h
    src/media/FfmpegTranscoder.h
    src/networking/ClientServerSession.h
    src/common/Types.h
    src/common/Logger.h
)

# Create executable
add_executable(dicom_gateway ${SOURCES} ${HEADERS})

# Link libraries
target_link_libraries(dicom_gateway
    ${DCMTK_LIBRARIES}
    ${FFMPEG_LIBRARIES}
    Threads::Threads
    $<$<PLATFORM_ID:Linux>:dl>
)

# Test executable
file(GLOB_RECURSE TEST_SOURCES "tests/*.cpp")
add_executable(dicom_gateway_tests ${TEST_SOURCES})

target_link_libraries(dicom_gateway_tests
    GTest::gtest
    GTest::gtest_main
    ${DCMTK_LIBRARIES}
    ${FFMPEG_LIBRARIES}
    Threads::Threads
    $<$<PLATFORM_ID:Linux>:dl>
)

include(GoogleTest)
gtest_discover_tests(dicom_gateway_tests)

# Installation
install(TARGETS dicom_gateway DESTINATION bin)
install(FILES ${HEADERS} DESTINATION include/dicom_gateway)

# Coverage (Linux with gcc/clang)
if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    find_program(GCOV_PATH gcov)
    find_program(LCOV_PATH lcov)
    find_program(GENHTML_PATH genhtml)
    
    if(GCOV_PATH AND LCOV_PATH AND GENHTML_PATH)
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --coverage")
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --coverage")
        
        add_custom_target(coverage
            COMMAND ${LCOV_PATH} --directory . --capture --output-file coverage.info
            COMMAND ${LCOV_PATH} --remove coverage.info '/usr/*' --output-file coverage.info
            COMMAND ${GENHTML_PATH} -o coverage coverage.info
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        )
    endif()
endif()
