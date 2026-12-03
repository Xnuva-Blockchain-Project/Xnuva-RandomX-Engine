cmake_minimum_required(VERSION 3.20)
project(XnuvaRandomXFoundation VERSION 0.1.0 LANGUAGES C CXX ASM)

# Standalone reusable RandomX v2 hashing library.
# This project NEVER chooses a fork height, changes blockchain consensus
# or creates/starts a mining daemon.
# Preserve an explicitly supplied normal variable from an embedding project.
# CMake CMP0126 OLD otherwise removes it when creating the cache entry.
if(NOT DEFINED RANDOMX_FOUNDATION_SOURCE_DIR)
  set(RANDOMX_FOUNDATION_SOURCE_DIR "" CACHE PATH
      "Optional local src/randomx checkout. Empty uses pinned XNUVA source.")
endif()
set(RANDOMX_FOUNDATION_PIN
    "853a3171ece198f60b5125a16dca83d68a8f53c3")

if(TARGET randomx)
  # Parent coin already owns the verified vendor target. Never add it twice.
  if(NOT RANDOMX_FOUNDATION_SOURCE_DIR)
    message(FATAL_ERROR "Existing randomx target requires explicit verified RANDOMX_FOUNDATION_SOURCE_DIR")
  endif()
  set(RANDOMX_FOUNDATION_RX_ROOT "${RANDOMX_FOUNDATION_SOURCE_DIR}")
  if(NOT EXISTS "${RANDOMX_FOUNDATION_RX_ROOT}/src/randomx.h" OR
     NOT EXISTS "${RANDOMX_FOUNDATION_RX_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Existing RandomX target requires a valid vendor source directory")
  endif()
  message(STATUS "Reusing parent RandomX target; verify target provenance independently")
elseif(RANDOMX_FOUNDATION_SOURCE_DIR)
  if(NOT EXISTS "${RANDOMX_FOUNDATION_SOURCE_DIR}/src/randomx.h" OR
     NOT EXISTS "${RANDOMX_FOUNDATION_SOURCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "Local RandomX directory must contain CMakeLists.txt and src/randomx.h")
  endif()
  set(RANDOMX_FOUNDATION_RX_ROOT "${RANDOMX_FOUNDATION_SOURCE_DIR}")
  message(WARNING
    "Using local RandomX source override: independently verify it matches "
    "the pinned version ${RANDOMX_FOUNDATION_PIN} before production integration")
  add_subdirectory("${RANDOMX_FOUNDATION_RX_ROOT}"
                   "${CMAKE_CURRENT_BINARY_DIR}/randomx-vendor" EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  # XNUVA's vendored RandomX exposes the nonstandard RANDOMX_FLAG_V2.
  # Vanilla upstream RandomX v1 is NOT interchangeable with this version.
  FetchContent_Declare(xnuva_randomx_pinned
    GIT_REPOSITORY https://github.com/Xnuva-Blockchain-Project/Xnuva.git
    GIT_TAG "${RANDOMX_FOUNDATION_PIN}"
    GIT_SHALLOW FALSE
    SOURCE_SUBDIR src/randomx
  )
  FetchContent_MakeAvailable(xnuva_randomx_pinned)
  set(RANDOMX_FOUNDATION_RX_ROOT
      "${xnuva_randomx_pinned_SOURCE_DIR}/src/randomx")
endif()

if(NOT TARGET randomx)
  message(FATAL_ERROR "Pinned RandomX source did not define 'randomx' target")
endif()
file(READ "${RANDOMX_FOUNDATION_RX_ROOT}/src/randomx.h" RANDOMX_FOUNDATION_API_HEADER)
if(NOT RANDOMX_FOUNDATION_API_HEADER MATCHES "RANDOMX_FLAG_V2")
  message(FATAL_ERROR "RandomX source lacks required XNUVA V2 consensus variant")
endif()

find_package(Threads REQUIRED)
add_library(xnuva_randomx_foundation STATIC
  src/engine.cpp
)
add_library(xnuva::randomx_foundation ALIAS xnuva_randomx_foundation)
target_compile_features(xnuva_randomx_foundation PUBLIC cxx_std_20)
target_include_directories(xnuva_randomx_foundation
  PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
  PRIVATE "${RANDOMX_FOUNDATION_RX_ROOT}/src"
)
target_link_libraries(xnuva_randomx_foundation
  PUBLIC randomx Threads::Threads
)

include(CTest)
if(BUILD_TESTING)
  add_executable(randomx-preparation-cancellation tests/preparation_cancellation.cpp)
  target_link_libraries(randomx-preparation-cancellation PRIVATE xnuva::randomx_foundation)
  add_test(NAME randomx-v2-preparation-cancellation COMMAND randomx-preparation-cancellation)
  set_tests_properties(randomx-v2-preparation-cancellation PROPERTIES TIMEOUT 120)
  add_executable(randomx-light-worker-equivalence tests/light_worker_equivalence.cpp)
  target_link_libraries(randomx-light-worker-equivalence PRIVATE xnuva::randomx_foundation)
  add_test(NAME randomx-v2-light-worker-equivalence COMMAND randomx-light-worker-equivalence)
  add_executable(randomx-concurrent-worker-equivalence
    tests/concurrent_worker_equivalence.cpp)
  target_compile_features(randomx-concurrent-worker-equivalence
    PRIVATE cxx_std_20)
  target_link_libraries(randomx-concurrent-worker-equivalence
    PRIVATE xnuva::randomx_foundation)
  add_test(NAME randomx-v2-concurrent-worker-equivalence
           COMMAND randomx-concurrent-worker-equivalence)
  add_test(NAME randomx-v2-accelerated-worker-equivalence COMMAND randomx-concurrent-worker-equivalence --accelerated)
  add_executable(randomx-full-memory-equivalence
    tests/full_memory_equivalence.cpp)
  target_compile_features(randomx-full-memory-equivalence
    PRIVATE cxx_std_20)
  target_link_libraries(randomx-full-memory-equivalence
    PRIVATE xnuva::randomx_foundation)
  add_test(NAME randomx-full-memory-v2-equivalence
           COMMAND randomx-full-memory-equivalence)
  add_executable(randomx-foundation-tests tests/engine_tests.cpp)
  target_compile_features(randomx-foundation-tests PRIVATE cxx_std_20)
  target_link_libraries(randomx-foundation-tests
    PRIVATE xnuva::randomx_foundation)
  add_test(NAME randomx-foundation-v2-vectors
           COMMAND randomx-foundation-tests)
endif()
