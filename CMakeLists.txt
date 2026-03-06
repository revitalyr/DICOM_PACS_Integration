cmake_minimum_required(VERSION 3.20)
project(dicom_gateway VERSION 1.0.0 LANGUAGES CXX)

# --- Global settings ---
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    set(CMAKE_CXX_SCAN_FOR_MODULES ON)
endif()

# --- Dependency search ---
find_package(Threads REQUIRED)
find_package(cpr CONFIG REQUIRED)
find_package(DCMTK CONFIG REQUIRED)
find_package(GTest CONFIG REQUIRED)

# FFmpeg: vcpkg has different components
find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(FFMPEG IMPORTED_TARGET
        libavcodec libavformat libavutil libswscale libavfilter)
endif()

if(NOT FFMPEG_FOUND)
    # Fallback: попытка найти через vcpkg-style отдельные пакеты
    find_package(ffmpeg CONFIG QUIET)
    if(ffmpeg_FOUND)
        set(FFMPEG_FOUND TRUE)
    endif()
endif()

if(FFMPEG_FOUND)
    message(STATUS "FFMPEG found - using real FFMPEG implementation")
else()
    message(STATUS "FFMPEG not found - using mock implementation")
endif()

# --- Common compilation options ---
add_library(common_compile_options INTERFACE)

if(MSVC)
    target_compile_options(common_compile_options INTERFACE
        /W4
        /WX
        /experimental:module
        /std:c++latest
        /Zc:__cplusplus
    )
    target_compile_definitions(common_compile_options INTERFACE
        _CRT_SECURE_NO_WARNINGS
        USE_FFMPEG=$<BOOL:${FFMPEG_FOUND}>
    )
else()
    target_compile_options(common_compile_options INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
    if(NOT (WIN32 AND CMAKE_CXX_COMPILER_ID STREQUAL "Clang"))
        target_compile_options(common_compile_options INTERFACE -fmodules-ts)
    endif()
    target_compile_definitions(common_compile_options INTERFACE
        USE_FFMPEG=$<BOOL:${FFMPEG_FOUND}>
    )
endif()

# --- Library with common logic and modules ---
add_library(dicom_gateway_lib STATIC)

target_sources(dicom_gateway_lib PUBLIC
    FILE_SET CXX_MODULES
    FILES
        src/common/types.ixx
        src/common/error_handling.ixx
        src/common/dicom_types.ixx
        src/common/logger.ixx
        src/common/logging.ixx
        src/common/common.ixx
        src/dicom/dicom_client.ixx
        src/dicom/dicom_server.ixx
        src/dicom/dicom_toolkit_adapter.ixx
        # src/media/FFMPEG_transcoder.ixx  # Temporarily excluded due to MSVC ICE
        # src/networking/session_manager.ixx  # Temporarily excluded due to MSVC ICE
        src/pacs/orthanc_connector.ixx
        src/processing/study_router.ixx
        src/processing/validation_rules.ixx
    BASE_DIRS src
)

target_link_libraries(dicom_gateway_lib PUBLIC
    common_compile_options
    DCMTK::DCMTK
    Threads::Threads
    cpr::cpr
    $<$<PLATFORM_ID:Linux>:dl>
)

# Link FFmpeg to the library so both executable and tests inherit it
if(FFMPEG_FOUND)
    if(PkgConfig_FOUND AND TARGET PkgConfig::FFMPEG)
        target_link_libraries(dicom_gateway_lib PUBLIC PkgConfig::FFMPEG)
    else()
        target_link_libraries(dicom_gateway_lib PUBLIC ${FFMPEG_LIBRARIES})
        target_include_directories(dicom_gateway_lib PUBLIC ${FFMPEG_INCLUDE_DIRS})
    endif()
endif()

# --- Main executable target ---
add_executable(dicom_gateway src/main.cpp)

target_link_libraries(dicom_gateway PRIVATE
    dicom_gateway_lib
)

# --- Demo executable target ---
add_executable(dicom_gateway_demo demo_main.cpp)

# Link libraries for demo
target_link_libraries(dicom_gateway_demo PRIVATE
    dicom_gateway_lib
    GTest::gtest GTest::gtest_main GTest::gmock GTest::gmock_main
)

# --- Test executable target ---
add_executable(dicom_gateway_tests
    tests/processing/ValidationRulesTest.cpp
    tests/processing/StudyRouterTest.cpp
    tests/dicom/DicomClientTest.cpp
    tests/dicom/DicomToolkitAdapterTest.cpp
    tests/pacs/OrthancConnectorTest.cpp
    tests/integration/IntegrationTest.cpp
    src/test_globals.cpp
)

target_link_libraries(dicom_gateway_tests PRIVATE
    dicom_gateway_lib
    GTest::gtest GTest::gtest_main GTest::gmock GTest::gmock_main
)

include(GoogleTest)
gtest_discover_tests(dicom_gateway_tests)

# --- Installation ---
install(TARGETS dicom_gateway dicom_gateway_demo dicom_gateway_tests DESTINATION bin)

# --- Code coverage (Optional) ---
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
            COMMENT "Generating code coverage report in ${CMAKE_BINARY_DIR}/coverage"
        )
    endif()
endif()