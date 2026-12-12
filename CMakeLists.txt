# The dependency rule (docs/architecture.md). A library may depend only on layers
# below it, and that is enforced here through target_link_libraries, not by
# convention. No cycles, nothing upward. salal_check_layering() at the bottom of
# this file checks it at configure time.
#
#   app                                  salal
#    |
#   sitka::ui, sitka::input              sitka, the component library (fetched below)
#    |
#   cedar::renderer, cedar::core         cedar, the renderer (fetched below)
#
#   foundation                           salal: the game PRNG, deterministic math, arenas,
#                                        the task pool, tunables. Depends on none of the above.
#
# A consuming game's simulation layer may depend on neither cedar::renderer nor sitka::ui.

# 3.25 for CMAKE_MSVC_DEBUG_INFORMATION_FORMAT (CMP0141): the Windows preset
# selects /Z7 embedded debug info, which ccache requires to cache MSVC objects.
cmake_minimum_required(VERSION 3.25)

# Refuse Visual Studio's bundled vcpkg. A developer shell (vcvars64, VsDevCmd) sets
# VCPKG_ROOT to it, over your own checkout, and the preset's toolchain follows: no
# binary cache, every port built from source. vcpkg installs the manifest's ports
# inside project(), so the check sits before it (PROJECT_IS_TOP_LEVEL isn't set yet,
# hence the source dir comparison). Top-level only: a game pulling salal in through
# FetchContent runs its own.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR AND CMAKE_TOOLCHAIN_FILE)
    block(SCOPE_FOR VARIABLES)
        string(REPLACE "\\" "/" toolchain "${CMAKE_TOOLCHAIN_FILE}")
        string(TOLOWER "${toolchain}" toolchain_lower)
        if(toolchain_lower MATCHES "^(.*/microsoft visual studio/.+/vc/vcpkg)(/|$)")
            string(LENGTH "${CMAKE_MATCH_1}" bundled_length)
            string(SUBSTRING "${toolchain}" 0 ${bundled_length} bundled)
            message(FATAL_ERROR
                "CMAKE_TOOLCHAIN_FILE is in Visual Studio's bundled vcpkg (${bundled}); a developer shell sets VCPKG_ROOT to it.\n"
                "Set VCPKG_ROOT to your own vcpkg checkout, then configure with --fresh or delete the build directory.")
        endif()
    endblock()
endif()

project(salal VERSION 0.1.0 LANGUAGES CXX)

# Everything on for the standalone build, everything off when a game pulls salal
# in through FetchContent, so a consumer builds only the layers it links.
option(SALAL_BUILD_UI "Build sitka's ui (sitka::ui) along with cedar and sitka's input types" ${PROJECT_IS_TOP_LEVEL})
option(SALAL_BUILD_APP "Build salal_app (implies SALAL_BUILD_UI, which app hosts)" ${PROJECT_IS_TOP_LEVEL})
option(SALAL_BUILD_SANDBOX "Build the sandbox app (implies SALAL_BUILD_APP)" ${PROJECT_IS_TOP_LEVEL})
option(SALAL_BUILD_TESTS "Build salal's tests and benchmarks" ${PROJECT_IS_TOP_LEVEL})

# app's HTTP dev server (docs/app-api.md, "Dev server"): compiled into Debug and RelWithDebInfo unless
# SALAL_WITH_DEV_SERVER is off, and into Release only for a profiling build. No listening socket in
# a shipped build. Ninja Multi-Config and Visual Studio build every configuration from one
# configure, so the choice is a generator expression, SALAL_DEV_SERVER_GENEX, true in the
# configurations that have the server; app defines SALAL_DEV_SERVER and links cpp-httplib only there.
option(SALAL_WITH_DEV_SERVER "Compile app's dev server into Debug and RelWithDebInfo" ON)
option(SALAL_DEV_SERVER_IN_RELEASE "Compile app's dev server into Release too, for profiling" OFF)
if(SALAL_WITH_DEV_SERVER AND SALAL_DEV_SERVER_IN_RELEASE)
    set(SALAL_DEV_SERVER_GENEX "$<CONFIG:Debug,RelWithDebInfo,Release>")
elseif(SALAL_WITH_DEV_SERVER)
    set(SALAL_DEV_SERVER_GENEX "$<CONFIG:Debug,RelWithDebInfo>")
else()
    set(SALAL_DEV_SERVER_GENEX "0")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# MSVC enforces C++20 declaration order for designated initializers (C7560);
# the matching error on Clang catches the same portability break locally.
# Feature-detected because AppleClang and GCC don't all know the warning group.
if(MSVC)
    add_compile_options(/utf-8)
else()
    include(CheckCXXCompilerFlag)
    check_cxx_compiler_flag("-Werror=reorder-init-list" SALAL_HAS_WERROR_REORDER_INIT_LIST)
    if(SALAL_HAS_WERROR_REORDER_INIT_LIST)
        add_compile_options(-Werror=reorder-init-list)
    endif()
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(PROJECT_IS_TOP_LEVEL)
    set_property(GLOBAL PROPERTY USE_FOLDERS ON)
endif()

if(SALAL_BUILD_TESTS)
    include(CTest)
endif()
include(cmake/SalalTesting.cmake)
include(cmake/SalalWindows.cmake)

# cedar (the renderer) and sitka (the component library and the input types), each its own
# repository, pinned here. FETCHCONTENT_SOURCE_DIR_CEDAR and FETCHCONTENT_SOURCE_DIR_SITKA
# point these at checkouts beside this one; the `local` preset sets both. They bring
# cedar_base_shader(), cedar_art(), sitka_tokens() and sitka_icons() with them, which a game
# calls as it called salal's. Their tests are theirs: neither builds them here.
include(FetchContent)
FetchContent_Declare(cedar GIT_REPOSITORY https://github.com/kcjonson/cedar.git GIT_TAG v0.1.0)
FetchContent_Declare(sitka GIT_REPOSITORY https://github.com/kcjonson/sitka.git GIT_TAG v0.1.0)
if(SALAL_BUILD_UI OR SALAL_BUILD_APP OR SALAL_BUILD_SANDBOX)
    set(SITKA_BUILD_UI ON CACHE BOOL "Build sitka_ui" FORCE)
else()
    set(SITKA_BUILD_UI OFF CACHE BOOL "Build sitka_ui" FORCE)
endif()
FetchContent_MakeAvailable(cedar sitka)

add_subdirectory(libs/foundation)
if(SALAL_BUILD_APP OR SALAL_BUILD_SANDBOX)
    add_subdirectory(libs/app)
endif()
if(SALAL_BUILD_SANDBOX)
    add_subdirectory(apps/sandbox)
endif()

# salal_check_layering(): the dependency rule at configure time. foundation links
# nothing above it and nothing with GL in it. app keeps GLFW and GL private, as the one
# place that names them (docs/app-api.md), and no public app header reaches a GL, GLES,
# OpenGL, GLFW or glad header, walked through sitka's and cedar's headers too. cpp-httplib
# is app's dev server's alone: foundation doesn't link it, no public header reaches it,
# and app links it only where SALAL_DEV_SERVER is defined. cedar and sitka check their own
# layering when they configure.
function(salal_check_layering)
    get_target_property(direct salal_foundation LINK_LIBRARIES)
    get_target_property(iface salal_foundation INTERFACE_LINK_LIBRARIES)
    foreach(dep IN LISTS direct iface)
        if(dep MATCHES "(^|[:<])(salal(_|::)app|sitka(_|::)[a-z_]+|cedar(_|::)[a-z_]+)>?$")
            message(FATAL_ERROR "Dependency rule: salal_foundation links ${dep}, a layer above it (docs/architecture.md).")
        endif()
        if(dep MATCHES "(^|[:<])(OpenGL::|GLEW::|glfw>?$)")
            message(FATAL_ERROR "foundation must stay GL-free; it links ${dep}.")
        endif()
        if(dep MATCHES "httplib")
            message(FATAL_ERROR "salal_foundation links ${dep}; cpp-httplib is app's dev server's alone (docs/app-api.md).")
        endif()
    endforeach()
    if(TARGET salal_app)
        cedar_check_gl_private(salal_app docs/app-api.md)
        _salal_check_dev_server_link()
        file(GLOB roots LIST_DIRECTORIES true "${PROJECT_SOURCE_DIR}/libs/*" "${sitka_SOURCE_DIR}/libs/*" "${cedar_SOURCE_DIR}/libs/*")
        cedar_check_public_headers(app "${PROJECT_SOURCE_DIR}/libs/app" "" docs/app-api.md ${roots})
    endif()
endfunction()

# Every app link that names cpp-httplib carries SALAL_DEV_SERVER_GENEX, the condition
# SALAL_DEV_SERVER is defined under, so a configuration without the server links none of
# it; with SALAL_WITH_DEV_SERVER off, nothing names it. A static library's PRIVATE link
# shows in its interface wrapped in $<LINK_ONLY:...>.
function(_salal_check_dev_server_link)
    set(guarded "$<${SALAL_DEV_SERVER_GENEX}:httplib::httplib>")
    get_target_property(direct salal_app LINK_LIBRARIES)
    get_target_property(iface salal_app INTERFACE_LINK_LIBRARIES)
    foreach(dep IN LISTS direct iface)
        if(dep MATCHES "httplib" AND (NOT SALAL_WITH_DEV_SERVER OR NOT (dep STREQUAL guarded OR dep STREQUAL "$<LINK_ONLY:${guarded}>")))
            message(FATAL_ERROR "app links ${dep}; cpp-httplib goes only where the dev server is compiled in, as ${guarded} (docs/app-api.md).")
        endif()
    endforeach()
endfunction()

salal_check_layering()

# salal_windows_manifest called from a consumer's own directory, as a game that fetches salal calls
# it. It does nothing off MSVC.
if(SALAL_BUILD_TESTS AND BUILD_TESTING AND MSVC)
    add_test(
        NAME salal_windows_manifest_works_from_a_consumer_directory
        COMMAND "${CMAKE_COMMAND}" --fresh -S "${PROJECT_SOURCE_DIR}/cmake/tests/consumer" -B "${PROJECT_BINARY_DIR}/consumer"
                -G "${CMAKE_GENERATOR}" "-DCMAKE_MAKE_PROGRAM=${CMAKE_MAKE_PROGRAM}" "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
                "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}" "-DVCPKG_INSTALLED_DIR=${VCPKG_INSTALLED_DIR}"
                "-DVCPKG_TARGET_TRIPLET=${VCPKG_TARGET_TRIPLET}" -DVCPKG_MANIFEST_INSTALL=OFF "-DSALAL_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
                "-DFETCHCONTENT_SOURCE_DIR_CEDAR=${cedar_SOURCE_DIR}" "-DFETCHCONTENT_SOURCE_DIR_SITKA=${sitka_SOURCE_DIR}"
    )
endif()
