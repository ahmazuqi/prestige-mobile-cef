cmake_minimum_required(VERSION 3.19)
project(prestige-mobile-cef VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── open.mp SDK ───────────────────────────────────────────────────────────────
include(FetchContent)

FetchContent_Declare(
    omp-sdk
    GIT_REPOSITORY https://github.com/openmultiplayer/open.mp-sdk.git
    GIT_TAG        main
)
FetchContent_MakeAvailable(omp-sdk)

# ── Plugin target ─────────────────────────────────────────────────────────────
add_library(prestige-mobile-cef SHARED
    src/main.cpp
)

target_include_directories(prestige-mobile-cef PRIVATE
    ${omp-sdk_SOURCE_DIR}/include
)

target_link_libraries(prestige-mobile-cef PRIVATE
    omp-sdk
)

target_compile_options(prestige-mobile-cef PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W3>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra>
)

# Output name
set_target_properties(prestige-mobile-cef PROPERTIES
    OUTPUT_NAME "prestige-mobile-cef"
    PREFIX ""
)

# ── Install ───────────────────────────────────────────────────────────────────
install(TARGETS prestige-mobile-cef DESTINATION plugins)
install(FILES include/samp-mobile-cef.inc DESTINATION pawno/include)
