# Cross toolchain: MSVC via msvc-wine, targeting 32-bit Windows (x86).
# Requires msvc-wine at /opt/msvc (AUR: msvc-wine-git). The bin/x86 entries
# are shell wrappers that invoke wine and set INCLUDE/LIB from their adjacent
# msvcenv.sh, so no environment sourcing or binfmt_misc is needed.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86)

set(MSVC_BIN "/opt/msvc/bin/x86" CACHE PATH "Directory containing the x86 msvc-wine wrappers")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES MSVC_BIN)

if (NOT EXISTS "${MSVC_BIN}/cl")
	message(FATAL_ERROR "MSVC x86 wrapper not found at ${MSVC_BIN}/cl - install msvc-wine-git or adjust MSVC_BIN")
endif()

set(CMAKE_C_COMPILER   "${MSVC_BIN}/cl")
set(CMAKE_CXX_COMPILER "${MSVC_BIN}/cl")
set(CMAKE_RC_COMPILER  "${MSVC_BIN}/rc")
if (EXISTS "${MSVC_BIN}/mt")
	set(CMAKE_MT "${MSVC_BIN}/mt")
endif()

# Skip executable link checks while probing vendored curl/mbedtls.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# With try-compiles not linking, FindThreads' POSIX probes spuriously succeed
# and yield CMAKE_THREAD_LIBS_INIT="-lpthreads" (FindThreads literally emits
# "-l<libname>"), which curl then exports into every link line. MSVC needs no
# thread library; pre-seed the libc-probe result so FindThreads takes its
# "pthread_create available without extra libs" branch: Threads_FOUND=TRUE,
# CMAKE_THREAD_LIBS_INIT empty, no bogus items anywhere.
set(CMAKE_HAVE_LIBC_PTHREAD ON CACHE BOOL "Threading needs no extra library on MSVC" FORCE)

# Optional local SFML package (VC2022, 32-bit) for building the servers.
set(SFML_ROOT "${CMAKE_CURRENT_LIST_DIR}/pkgs/SFML-2.6.2")
if (EXISTS "${SFML_ROOT}/lib/cmake/SFML")
	list(APPEND CMAKE_FIND_ROOT_PATH "${SFML_ROOT}")
endif()

# Restrict dependency searches to the SFML package so host Linux libraries
# can never be linked into the Windows binaries.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
