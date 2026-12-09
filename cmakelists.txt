cmake_minimum_required(VERSION 3.16)
project(KyronEngine VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Optimization Compiler Flags
if(MSVC)
    add_compile_options(/W4 /O2 /permissive-)
else()
    add_compile_options(-Wall -Wextra -O3 -pthread)
endif()

find_package(Threads REQUIRED)

# Header Directory Search Path
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/backend/include
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/uWebSockets/src
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/uSockets/src
)

# uSockets is a C library that must be compiled, not just included as headers
file(GLOB USOCKETS_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/uSockets/src/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/uSockets/src/eventing/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/uSockets/src/crypto/*.c
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/uSockets/src/crypto/*.cpp
)
add_library(uSockets STATIC ${USOCKETS_SOURCES})
target_compile_definitions(uSockets PUBLIC LIBUS_USE_OPENSSL)

# --- libfvad: voice activity detection ---
set(FVAD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/libfvad)

add_library(fvad STATIC
    ${FVAD_DIR}/src/fvad.c
    ${FVAD_DIR}/src/vad/vad_core.c
    ${FVAD_DIR}/src/vad/vad_filterbank.c
    ${FVAD_DIR}/src/vad/vad_gmm.c
    ${FVAD_DIR}/src/vad/vad_sp.c
    ${FVAD_DIR}/src/signal_processing/division_operations.c
    ${FVAD_DIR}/src/signal_processing/energy.c
    ${FVAD_DIR}/src/signal_processing/get_scaling_square.c
    ${FVAD_DIR}/src/signal_processing/resample_48khz.c
    ${FVAD_DIR}/src/signal_processing/resample_by_2_internal.c
    ${FVAD_DIR}/src/signal_processing/resample_fractional.c
    ${FVAD_DIR}/src/signal_processing/spl_inl.c
)

target_include_directories(fvad PUBLIC
    ${FVAD_DIR}/include
    ${FVAD_DIR}/src
)

# --- whisper.cpp: speech to text ---
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/third_party/whisper.cpp)

# Explicitly Define Backend Source Files
set(SOURCES
    backend/src/main.cpp
    backend/src/audio_processor.cpp
    backend/src/transcriber.cpp
    backend/src/brain.cpp
    backend/src/search.cpp
    backend/src/apps.cpp
    
)

# Create Executable Target
add_executable(kyron_backend ${SOURCES}
    backend/include/brain.hpp
    backend/src/brain.cpp
    backend/include/search.hpp
    backend/src/search.cpp
    backend/include/apps.hpp
    backend/src/apps.cpp)

# Link Required Libraries
target_link_libraries(kyron_backend PRIVATE
    uSockets
    Threads::Threads
    ssl
    crypto
    z
    uv
    ws2_32
    iphlpapi
    userenv
    dbghelp
    ole32
    advapi32
    uuid
    shell32
    psapi
    winhttp
    fvad
    whisper
   
    
)
