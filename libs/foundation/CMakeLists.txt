find_package(glm CONFIG REQUIRED)

add_library(salal_foundation STATIC
    debug/Tunables.cpp
    threading/TaskPool.cpp
)
add_library(salal::foundation ALIAS salal_foundation)

target_compile_features(salal_foundation PUBLIC cxx_std_20)

# Bit-identical floating point across x64 and arm64. DeterministicMath and HashNoise are
# header-inline Horner polynomials, and Clang fuses a*b+c into an FMA wherever the target
# has one (arm64 always, x64 only with -mfma); the golden bit patterns were computed without
# fusion and failed on the first macOS run. PUBLIC because the math is inlined into every
# TU that includes the headers. MSVC's default /fp:precise does not contract.
target_compile_options(salal_foundation PUBLIC
    $<$<AND:$<CXX_COMPILER_ID:GNU,Clang,AppleClang>,$<NOT:$<CXX_COMPILER_FRONTEND_VARIANT:MSVC>>>:-ffp-contract=off>
)

# The library directory is the include root: consumers write <random/Rng.h>,
# <math/DeterministicMath.h>, the spellings worldsim has always used. The math types,
# colour, the log and UTF-8 are cedar::core's now, under <cedar/...>, and the input
# types are sitka::input's, under <sitka/input/...>.
target_include_directories(salal_foundation
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include>
)

# PUBLIC and per-config, for a game that tests it and links foundation alone. cedar::core
# defines the same, for its Log.h. A generator expression, not if(CMAKE_BUILD_TYPE),
# because multi-config generators leave CMAKE_BUILD_TYPE empty.
target_compile_definitions(salal_foundation PUBLIC $<$<CONFIG:Debug,RelWithDebInfo>:DEVELOPMENT_BUILD>)

# glm only (HashNoise.h exposes glm types). No GL, no sockets, and nothing of cedar's or sitka's.
target_link_libraries(salal_foundation PUBLIC glm::glm)

set_target_properties(salal_foundation PROPERTIES FOLDER salal)

salal_add_tests(foundation)
