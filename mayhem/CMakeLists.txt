# Fuzz build of tuna: compiles upstream's OWN source list (src/CMakeLists.txt, deps/CMakeLists.txt)
# into a static library instead of the OBS plugin MODULE, so harnesses can call the plugin's code.
# Mirrors the top-level CMakeLists.txt (which only builds a MODULE .so and needs the OBS cmake bootstrap).
cmake_minimum_required(VERSION 3.16...3.26)
project(tuna VERSION 1.9.12 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(UPSTREAM ${CMAKE_CURRENT_SOURCE_DIR}/..)

add_library(${CMAKE_PROJECT_NAME} STATIC)
add_subdirectory(${UPSTREAM}/deps ${CMAKE_BINARY_DIR}/deps)

add_definitions(-DBUILD_TIME="fuzz")
add_definitions(-DTUNA_VERSION="${PROJECT_VERSION}")
find_package(CURL REQUIRED)
find_package(ZLIB REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBMPDCLIENT REQUIRED libmpdclient)
include_directories(${LIBMPDCLIENT_INCLUDE_DIRS} ${CURL_INCLUDE_DIRS} ${CPPHTTPLIB_INCLUDE_DIRS} ${TAGLIB_INCLUDE_DIRS})
add_definitions(-DTAGLIB_STATIC)
add_definitions(-DSPOTIFY_CREDENTIALS=\"MISSING\")
add_definitions(-DLASTFM_CREDENTIALS=\"MISSING\")
target_compile_definitions(${PROJECT_NAME} PRIVATE "-DGIT_BRANCH=\"mayhem\"" "-DGIT_COMMIT_HASH=\"fuzz\"")
add_subdirectory(${UPSTREAM}/src ${CMAKE_BINARY_DIR}/src)
target_sources(${PROJECT_NAME} PRIVATE ${UPSTREAM}/src/util/window/window_helper_nix.cpp)

find_package(libobs REQUIRED)
find_package(obs-frontend-api REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Widgets Core)
target_link_libraries(${PROJECT_NAME} PUBLIC OBS::obs-frontend-api OBS::libobs Qt6::Core Qt6::Widgets
    ${TAGLIB_TARGET} ${LIBMPDCLIENT_LIBRARIES} ZLIB::ZLIB X11)
set_target_properties(${PROJECT_NAME} PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON)
# upstream configures this into src/; keep it in the build dir (the "../" include resolves via gen/src)
configure_file(${UPSTREAM}/src/plugin-macros.h.in ${CMAKE_BINARY_DIR}/gen/plugin-macros.generated.h)
file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/gen/src)
target_include_directories(${PROJECT_NAME} PUBLIC ${CMAKE_BINARY_DIR}/gen/src ${UPSTREAM}/src)
target_compile_options(${PROJECT_NAME} PRIVATE -include ${CMAKE_CURRENT_SOURCE_DIR}/compat/obs31_frontend.h)

# The libcurl mock calls tuna's WRITEFUNCTION/HEADERFUNCTION callbacks through curl's C callback type,
# exactly as libcurl does (tuna declares them with std::string*/FILE* last parameters). UBSan's
# -fsanitize=function flags that call in the mock only, so it is relaxed for this one mock file.
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/harnesses/curl_shim.cpp PROPERTIES COMPILE_OPTIONS "-fno-sanitize=function")

# Harnesses: each linked twice, with the fuzzing engine and with the standalone run-once driver.
set(FUZZ_ENGINE "" CACHE STRING "fuzzer engine link flags (LIB_FUZZING_ENGINE)")
set(STANDALONE_OBJ "" CACHE STRING "standalone driver object")
set(LSAN_OFF "" CACHE STRING "lsan_off object")
set(OUT_DIR "${CMAKE_BINARY_DIR}" CACHE STRING "where the harness binaries go")
option(TUNA_SELFTEST "build the selftest instead of the harnesses" OFF)
if(NOT TUNA_SELFTEST)
foreach(h fuzz_web_post fuzz_format fuzz_spotify fuzz_itunes_cover fuzz_lastfm_icecast fuzz_embedded_tags)
  foreach(v "" "-standalone")
    add_executable(${h}${v} ${CMAKE_CURRENT_SOURCE_DIR}/harnesses/${h}.cpp ${CMAKE_CURRENT_SOURCE_DIR}/harnesses/curl_shim.cpp ${CMAKE_CURRENT_SOURCE_DIR}/harnesses/obs_host.cpp)
    if(v STREQUAL "")
      separate_arguments(_eng UNIX_COMMAND "${FUZZ_ENGINE}")
      target_link_options(${h}${v} PRIVATE ${_eng})
    else()
      target_link_libraries(${h}${v} PRIVATE ${STANDALONE_OBJ})
    endif()
    target_link_libraries(${h}${v} PRIVATE ${PROJECT_NAME} ${LSAN_OFF})
    set_target_properties(${h}${v} PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR})
  endforeach()
endforeach()
endif()

# Functional oracle (normal flags build): known-input -> known-output checks over the same public paths.
if(TUNA_SELFTEST)
  add_executable(tuna_selftest ${CMAKE_CURRENT_SOURCE_DIR}/harnesses/selftest.cpp ${CMAKE_CURRENT_SOURCE_DIR}/harnesses/curl_shim.cpp ${CMAKE_CURRENT_SOURCE_DIR}/harnesses/obs_host.cpp)
  target_link_libraries(tuna_selftest PRIVATE ${PROJECT_NAME})
  set_target_properties(tuna_selftest PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF RUNTIME_OUTPUT_DIRECTORY ${OUT_DIR})
endif()
