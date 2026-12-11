cmake_minimum_required (VERSION 3.20)
project (PathNoWorks VERSION 0.2.0 LANGUAGES CXX)

# PathNoWorks: Pathworks-style DECnet desktop tools on top of cppdecnet.
# The tools talk to a running decnetd through its API socket; libdecnet is
# linked only for its protocol codecs (JSON, NICE, later DAP).

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)
set (CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (NOT CMAKE_BUILD_TYPE)
    set (CMAKE_BUILD_TYPE RelWithDebInfo)
endif ()

if (MSVC)
    add_compile_options (/W4 /permissive- /Zc:__cplusplus /utf-8
                         /wd4100 /wd4458)
else ()
    add_compile_options (-Wall -Wextra -Wpedantic -Wshadow -Wno-unused-parameter)
endif ()

# ----------------------------------------------------------------- cppdecnet

set (CPPDECNET_DIR "${CMAKE_SOURCE_DIR}/../Decnet/cppdecnet"
     CACHE PATH "cppdecnet source tree")

if (MSVC)
    # No make on Windows: build cppdecnet from its own CMake project, which
    # also gives decnetd and dnfal.  Its compile definitions (Windows
    # version, no min/max macros and so on) come with the decnet target.
    get_filename_component (CPPDECNET_DIR "${CPPDECNET_DIR}" ABSOLUTE)
    set (CPPDECNET_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory ("${CPPDECNET_DIR}" cppdecnet)
    set (CPPDECNET_BIN "${CMAKE_BINARY_DIR}/cppdecnet")    # decnetd, dnfal
    find_package (Threads REQUIRED)
else ()
set (CPPDECNET_FLAVOUR "release"
     CACHE STRING "cppdecnet build to link: release, or debug (sanitizers)")
set_property (CACHE CPPDECNET_FLAVOUR PROPERTY STRINGS release debug)

get_filename_component (CPPDECNET_DIR "${CPPDECNET_DIR}" ABSOLUTE)
if (NOT EXISTS "${CPPDECNET_DIR}/include/decnet/node.h")
    message (FATAL_ERROR "cppdecnet not found at ${CPPDECNET_DIR}; "
                         "set -DCPPDECNET_DIR=...")
endif ()

set (CPPDECNET_BUILD_DIR "${CPPDECNET_DIR}/build/${CPPDECNET_FLAVOUR}")
set (CPPDECNET_LIB "${CPPDECNET_BUILD_DIR}/lib/libdecnet.a")
set (CPPDECNET_BIN "${CPPDECNET_BUILD_DIR}/bin")

# libpcap, for Ethernet circuits and MOP: cppdecnet uses it if it finds it
# (auto), or not at all (no).  Its build doesn't notice the change by
# itself: make -C <cppdecnet> BUILD=<flavour> clean after changing this.
set (CPPDECNET_PCAP "auto"
     CACHE STRING "cppdecnet with libpcap: auto, or no")
set_property (CACHE CPPDECNET_PCAP PROPERTY STRINGS auto no)
set (CPPDECNET_MAKE_ARGS)
if (CPPDECNET_PCAP STREQUAL "no")
    list (APPEND CPPDECNET_MAKE_ARGS HAVE_PCAP=no)
endif ()

# cppdecnet builds with its own Makefile.  Run it every build; it does
# nothing when the library is up to date.
find_program (MAKE_PROGRAM NAMES gmake make REQUIRED)
add_custom_target (cppdecnet
    COMMAND ${MAKE_PROGRAM} -C "${CPPDECNET_DIR}" BUILD=${CPPDECNET_FLAVOUR}
            ${CPPDECNET_MAKE_ARGS} lib daemon tools
    BYPRODUCTS "${CPPDECNET_LIB}"
    COMMENT "Building cppdecnet (${CPPDECNET_FLAVOUR})"
    USES_TERMINAL)

find_package (Threads REQUIRED)

# cppdecnet's TLS (its https) comes with OpenSSL, when it is installed; the
# library then needs it to link, whatever we use of it.
set (CPPDECNET_LIBS Threads::Threads)
find_package (OpenSSL QUIET)
if (OpenSSL_FOUND)
    list (APPEND CPPDECNET_LIBS OpenSSL::SSL OpenSSL::Crypto)
endif ()

add_library (decnet STATIC IMPORTED GLOBAL)
set_target_properties (decnet PROPERTIES
    IMPORTED_LOCATION "${CPPDECNET_LIB}"
    INTERFACE_INCLUDE_DIRECTORIES "${CPPDECNET_DIR}/include"
    INTERFACE_LINK_LIBRARIES "${CPPDECNET_LIBS}")
add_dependencies (decnet cppdecnet)

# The debug flavour of libdecnet is built with the sanitizers, so anything
# that links it must be too.
if (CPPDECNET_FLAVOUR STREQUAL "debug")
    add_compile_options (-fsanitize=address,undefined -fno-omit-frame-pointer)
    add_link_options (-fsanitize=address,undefined)
endif ()
endif ()    # MSVC

# -------------------------------------------------------------------- targets

add_subdirectory (lib/pnwclient)
add_subdirectory (lib/pnwdap)
add_subdirectory (lib/pnwcterm)
add_subdirectory (lib/pnwterm)
add_subdirectory (lib/pnwlat)
add_subdirectory (lib/pnwmail)
add_subdirectory (lib/pnwnice)
add_subdirectory (tools/pnw-ncp)
add_subdirectory (tools/pnw-nft)
add_subdirectory (tools/pnw-fs)
add_subdirectory (tools/pnw-sethost)
add_subdirectory (tools/pnw-lat)
add_subdirectory (tools/pnw-mail)
add_subdirectory (tools/pnw-mop)
add_subdirectory (tools/pnw-x11)
add_subdirectory (gui)

# The tests, which want a Unix sh for their smoke scripts (Git's, on
# Windows).  A packaging build turns them off.
option (PNW_TESTS "Build the tests" ON)
if (PNW_TESTS)
    enable_testing ()
    add_subdirectory (tests)
endif ()
