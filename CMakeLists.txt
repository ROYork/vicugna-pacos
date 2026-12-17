cmake_minimum_required(VERSION 3.31)

project(VicugnaPacosPrj LANGUAGES CXX)


set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

# --- date ---
find_package(date QUIET)
if(NOT date_FOUND)
  message(STATUS "date not found locally — fetching v3.0.4")
  FetchContent_Declare(
    date
    GIT_REPOSITORY https://github.com/HowardHinnant/date
    GIT_TAG        v3.0.4
  )
  FetchContent_MakeAvailable(date)
endif()

# --- glaze (always fetch specific version) ---
# glaze only generates install rules when it is the top-level project; vp_api's
# export set depends on them, so force them on.
set(glaze_INSTALL ON CACHE BOOL "Generate installation rules for glaze" FORCE)
FetchContent_Declare(
  glaze
  GIT_REPOSITORY https://github.com/stephenberry/glaze.git
  GIT_TAG        v9.1.0
)
# Glaze's HTTP/WebSocket clients need TLS (OpenSSL) and ASIO.
set(glaze_ENABLE_SSL ON CACHE BOOL "Enable SSL/TLS support in glaze networking" FORCE)
FetchContent_MakeAvailable(glaze)
include(${glaze_SOURCE_DIR}/cmake/glaze-asio.cmake)
# Use standalone Asio only. If glaze picks a system Boost it adds /opt/homebrew/include
# (or similar) to the include path, which can shadow the IXWebSocket headers we fetch
# with an older system-installed IXWebSocket and cause ABI mismatches.
set(CMAKE_DISABLE_FIND_PACKAGE_Boost ON)
glaze_setup_asio()
unset(CMAKE_DISABLE_FIND_PACKAGE_Boost)

# --- GoogleTest ---
find_package(GTest QUIET)
if(NOT GTest_FOUND)
  message(STATUS "GTest not found locally — fetching v1.17.0")
  FetchContent_Declare(
    GoogleTest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG        v1.17.0
  )
  FetchContent_MakeAvailable(GoogleTest)
endif()

# --- IXWebSocket (always fetch — needs specific TLS configuration) ---
FetchContent_Declare(
  ixwebsocket
  GIT_REPOSITORY https://github.com/machinezone/IXWebSocket.git
  GIT_TAG        v13.0.0
  SYSTEM
)
set(USE_TLS ON CACHE BOOL "Enable TLS support" FORCE)
set(USE_OPEN_SSL ON CACHE BOOL "Use OpenSSL for TLS" FORCE)
FetchContent_MakeAvailable(ixwebsocket)
target_compile_options(ixwebsocket PRIVATE -w)

# Reference Python API (not built — downloaded for developer reference only)
FetchContent_Declare(
  alpaca_py
  GIT_REPOSITORY https://github.com/alpacahq/alpaca-py.git
  GIT_TAG        v0.45.0
  SOURCE_SUBDIR  _does_not_exist_
)
FetchContent_MakeAvailable(alpaca_py)

enable_testing()

add_subdirectory(vp_api)
add_subdirectory(vp_trading)
add_subdirectory(vp_marketdata)
add_subdirectory(vp_examples)
