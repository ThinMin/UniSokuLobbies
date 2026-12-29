cmake_minimum_required(VERSION 3.15)
project(SokuLobbies)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Vendored mbedtls/curl submodules declare ancient cmake_minimum_required
# versions; CMake 4 refuses them without this shim. Harmless on CMake 3.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5 CACHE STRING
	"Minimum policy version to assume for vendored subprojects")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/pkgs")

# POSIX only. On Windows, C++ threads need no extra library, and FindThreads'
# probes are unreliable behind CMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY
# (check_library_exists skips linking and spuriously "finds" pthreads).
if (NOT WIN32)
	find_package(Threads REQUIRED)
endif()

# Default listing-server host baked into the server binary
set(MAIN_SERVER_HOST "pinkysmile.fr" CACHE STRING "Default main lobby directory host")

if (CMAKE_BUILD_TYPE STREQUAL Debug)
	if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
		add_compile_options(-W -Wall -Wextra)
	endif ()
	add_compile_definitions(_DEBUG=1)
else ()
	add_compile_definitions(NDEBUG=1)
endif ()
if (NOLOG)
	add_compile_definitions(_LOBBYNOLOG=1)
endif()
if (ASAN)
	if (WIN32)
		if (NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
			add_compile_options(/fsanitize=address)
			add_link_options(/fsanitize=address)
		endif()
	else ()
		add_compile_options(-fsanitize=address)
		add_link_options(-fsanitize=address)
	endif ()
endif ()

include_directories(src/Common)

option(SOKULOBBIES_CLIENT_ONLY "Build the Win32 client without the SFML server targets" OFF)
if (SOKULOBBIES_CLIENT_ONLY)
	if (NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
		message(FATAL_ERROR "The client needs 32-bit MSVC. Use -A Win32 or toolchain-x86-sfml.cmake.")
	endif()
else()
add_executable(
	SokuLobbiesMainServer
	src/Common/Socket.hpp
	src/Common/Socket.cpp
	src/MainServer/main.cpp
	src/Common/GuardedMutex.cpp
	src/Common/GuardedMutex.hpp
	src/Common/Utils.cpp
	src/Common/Utils.hpp
)
if (WIN32)
	target_link_libraries(SokuLobbiesMainServer ws2_32)
endif()

# Probe SFML 3 in CONFIG mode only. pkgs/FindSFML.cmake is a 2.x-era module and
# ignores the requested version; letting it answer the "SFML 3" probe would set
# SFML_MAJOR=3 and compile the SFML3 path against 2.6.2 headers.
find_package(SFML 3 QUIET CONFIG COMPONENTS Network System)

if (SFML_FOUND)
    set(SFML_MAJOR 3)
else()
    find_package(SFML 2 COMPONENTS network system)
    if (SFML_FOUND)
    	set(SFML_MAJOR 2)
    endif ()
endif()



include(CMakePrintHelpers)

cmake_print_variables(SFML_VERSION)
cmake_print_variables(SFML_FOUND)
cmake_print_variables(SFML_MAJOR)

# Resolve SFML link libraries from the detection above. Config mode (SFML 2.6.2
# package) exposes lowercase imported targets; SFML 3 exposes SFML::*; module
# mode exposes plain variables. Cover all three, then derive the API define
# from SFML_MAJOR so it always matches the headers actually found.
if (NOT SFML_MAJOR)
	message(FATAL_ERROR "SFML not found: install libsfml-dev, or set SFML_DIR to an extracted prebuilt package")
endif()
if (TARGET sfml-network)
	set(SOKU_SFML_LIBS sfml-network sfml-system)
elseif (TARGET SFML::Network)
	set(SOKU_SFML_LIBS SFML::Network SFML::System)
elseif (SFML_NETWORK_LIBRARY)
	set(SOKU_SFML_LIBS ${SFML_NETWORK_LIBRARY} ${SFML_SYSTEM_LIBRARY})
elseif (SFML_LIBRARIES)
	set(SOKU_SFML_LIBS ${SFML_LIBRARIES})
else()
	message(FATAL_ERROR "SFML ${SFML_MAJOR} was found but exposes no linkable targets or variables; check the SFML package layout")
endif()
set(SOKU_SFML_API_DEFINE SFML${SFML_MAJOR})
cmake_print_variables(SOKU_SFML_LIBS)


add_executable(
		SokuLobbiesServer
		src/Server/main.cpp
		src/Common/Packet.hpp
		src/Common/Packet.cpp
		src/Common/Socket.hpp
		src/Common/Socket.cpp
		src/Server/Connection.cpp
		src/Server/Connection.hpp
		src/Server/Server.cpp
		src/Server/Server.hpp
		src/Common/GuardedMutex.cpp
		src/Common/GuardedMutex.hpp
		src/Common/Utils.cpp
		src/Common/Utils.hpp
		src/Common/encodingConverter.cpp
		src/Common/encodingConverter.hpp
		src/Common/shiftJISConvTable.inl
		src/Common/shiftJISReverseConvTable.inl
	)
target_compile_definitions(SokuLobbiesServer PRIVATE MAIN_SERVER_HOST="${MAIN_SERVER_HOST}" ${SOKU_SFML_API_DEFINE})
if (SFML_INCLUDE_DIRS)
	target_include_directories(SokuLobbiesServer PRIVATE ${SFML_INCLUDE_DIRS})
elseif (SFML_INCLUDE_DIR)
	target_include_directories(SokuLobbiesServer PRIVATE ${SFML_INCLUDE_DIR})
endif()
target_link_libraries(SokuLobbiesServer PRIVATE ${SOKU_SFML_LIBS})
if (NOT WIN32)
	target_link_libraries(SokuLobbiesServer PRIVATE Threads::Threads)
endif()
if (WIN32)
	target_link_libraries(SokuLobbiesServer PRIVATE ws2_32 shlwapi)
	if (MSVC)
		target_compile_options(SokuLobbiesServer PRIVATE /utf-8)
		target_compile_definitions(SokuLobbiesServer PRIVATE _CRT_SECURE_NO_WARNINGS)
	endif()
else()
	target_compile_options(SokuLobbiesServer PRIVATE -Wall -Wextra)
endif()
endif() # server targets

if ("${CMAKE_CXX_COMPILER_ID}" STREQUAL "MSVC")
	add_definitions(-DWINVER=0x0600 -D_WIN32_WINNT=0x0600)
	if (CMAKE_BUILD_TYPE STREQUAL Debug)
		set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDebug")
	else()
		set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")
	endif()
	add_subdirectory(src/SokuMod/SokuLib)

	# The vendored SokuLib submodule defines its test targets unconditionally,
	# and its tests have drifted out of sync with the library headers (they
	# reference members that no longer exist). The mod only needs the SokuLib
	# static library, so exclude the test binaries from the default build.
	# Explicit `cmake --build build --target SokuLibTests` still works.
	foreach(_soku_test_target IN ITEMS SokuLibTests SokuLibDllTests)
		if (TARGET ${_soku_test_target})
			set_property(TARGET ${_soku_test_target} PROPERTY EXCLUDE_FROM_ALL ON)
		endif()
	endforeach()

	# mbedTLS
	option(ENABLE_PROGRAMS "" OFF)
	option(ENABLE_TESTING "" OFF)
	option(INSTALL_MBEDTLS_HEADERS "" OFF)
	option(MBEDTLS_FATAL_WARNINGS "" OFF)
	add_subdirectory(src/SokuMod/mbedtls EXCLUDE_FROM_ALL)

	add_library(mbedtls_shim INTERFACE)
	target_include_directories(mbedtls_shim INTERFACE src/SokuMod/mbedtls/include src/SokuMod/mbedtls/library)
	target_link_libraries(mbedtls_shim INTERFACE mbedtls mbedx509 mbedcrypto)

	set(MBEDTLS_INCLUDE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src/SokuMod/mbedtls/include" CACHE PATH "" FORCE)
	set(MBEDTLS_LIBRARY mbedtls CACHE STRING "" FORCE)
	set(MBEDX509_LIBRARY mbedx509 CACHE STRING "" FORCE)
	set(MBEDCRYPTO_LIBRARY mbedcrypto CACHE STRING "" FORCE)

	# Do not let curl pick up host (Linux) ZLIB/PSL in cross builds
	set(CMAKE_DISABLE_FIND_PACKAGE_ZLIB   TRUE)
	set(CMAKE_DISABLE_FIND_PACKAGE_LibPSL TRUE)


	# cURL
	option(BUILD_CURL_EXE           "" OFF)
	option(BUILD_SHARED_LIBS        "" OFF)
	option(BUILD_TESTING            "" OFF)
	option(CURL_STATIC_CRT          "" ON)
	option(HTTP_ONLY                "" ON)
	option(CURL_DISABLE_CRYPTO_AUTH "" ON)
	option(ENABLE_MANUAL            "" OFF)
	option(CURL_USE_OPENSSL         "" OFF)
	option(CURL_USE_MBEDTLS         "" ON)
	option(CURL_DISABLE_LDAP        "" ON)
	option(CURL_ZLIB                "" OFF)
	option(CMAKE_USE_LIBSSH2        "" OFF)
	option(ENABLE_UNIX_SOCKETS      "" OFF)
	option(CURL_CA_BUNDLE           "" none)
	option(CURL_CA_PATH             "" none)
	option(CURL_WINDOWS_SSPI        "" OFF)
	option(CURL_ENABLE_EXPORT_TARGET "" OFF)

	# curl's USE_LIBIDN2 probe is check_library_exists("idn2", ...), which
	# spuriously succeeds when try-compiles do not link and injects a
	# nonexistent idn2.lib into libcurl's link interface (fatal LNK1104).
	# IDN is not needed; disabling the option makes curl set HAVE_LIBIDN2 OFF.
	set(USE_LIBIDN2 OFF CACHE BOOL "" FORCE)

	# workaround for curl 7.85: lib/CMakeLists.txt calls export(TARGETS) unguarded
	# and the mbedtls targets are in no export set -> neutralize export() entirely
	function(export)
	endfunction()

	add_subdirectory(src/SokuMod/curl EXCLUDE_FROM_ALL)

	set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} /Brepro")
	set(CMAKE_MODULE_LINKER_FLAGS "${CMAKE_MODULE_LINKER_FLAGS} /Brepro")
	set(CMAKE_SHARED_LINKER_FLAGS "${CMAKE_SHARED_LINKER_FLAGS} /Brepro")

	add_library(
		"SokuLobbiesMod"
		MODULE
		src/SokuMod/version.rc
		src/SokuMod/main.cpp
		src/Common/Packet.hpp
		src/Common/Packet.cpp
		src/Common/Socket.hpp
		src/Common/Socket.cpp
		src/SokuMod/LobbyMenu.cpp
		src/SokuMod/LobbyMenu.hpp
		src/SokuMod/Connection.cpp
		src/SokuMod/Connection.hpp
		src/SokuMod/RelayBridge.cpp
		src/SokuMod/RelayBridge.hpp
		src/SokuMod/Blocklist.cpp
		src/SokuMod/Blocklist.hpp
		src/SokuMod/InputBox.cpp
		src/SokuMod/InputBox.cpp
		src/SokuMod/IniConfig.cpp
		src/SokuMod/IniConfig.hpp
		src/SokuMod/InLobbyMenu.cpp
		src/SokuMod/InLobbyMenu.cpp
		src/SokuMod/getPublicIp.hpp
		src/SokuMod/getPublicIp.cpp
		src/SokuMod/Player.cpp
		src/SokuMod/Player.hpp
		src/Common/GuardedMutex.cpp
		src/Common/GuardedMutex.hpp
		src/Common/Utils.cpp
		src/Common/Utils.hpp
		src/SokuMod/data.hpp
		src/SokuMod/AchievementsMenu.cpp
		src/SokuMod/AchievementsMenu.hpp
		src/SokuMod/StatsMenu.cpp
		src/SokuMod/StatsMenu.hpp
		src/SokuMod/OptionsMenu.cpp
		src/SokuMod/OptionsMenu.hpp
		src/SokuMod/LobbyData.cpp
		src/SokuMod/LobbyData.hpp
		src/SokuMod/SmallHostlist.cpp
		src/SokuMod/SmallHostlist.hpp
		src/SokuMod/BackgroundHost.cpp
		src/SokuMod/createUTFTexture.cpp
		src/SokuMod/createUTFTexture.hpp
		src/SokuMod/ipv6map.cpp
		src/Common/encodingConverter.cpp
		src/Common/encodingConverter.hpp
		src/Common/shiftJISConvTable.inl
		src/Common/shiftJISReverseConvTable.inl
	)
	target_compile_options(SokuLobbiesMod PRIVATE /Zi /utf-8)
	target_compile_definitions("SokuLobbiesMod" PRIVATE DIRECTINPUT_VERSION=0x0800 _CRT_SECURE_NO_WARNINGS)
	target_link_libraries(
		SokuLobbiesMod
		SokuLib
		shlwapi
		shell32
		ws2_32
		d3dx9
		imm32
		ole32
		version
		CURL::libcurl
		mbedtls_shim
	)
	target_link_directories(SokuLobbiesMod PRIVATE lib)
	target_include_directories(SokuLobbiesMod PRIVATE lib/include)
	target_compile_definitions(SokuLobbiesMod PRIVATE _LOBBYNOLOG=1)

	option(SOKULOBBIES_BUILD_TESTS "Build SokuLobbies unit tests" OFF)
	if (SOKULOBBIES_BUILD_TESTS)
		enable_testing()
		add_executable(SokuLobbiesIniConfigTests
			tests/IniConfigTests.cpp
			src/SokuMod/IniConfig.cpp
			src/SokuMod/IniConfig.hpp
		)
		add_test(NAME SokuLobbiesIniConfigTests COMMAND SokuLobbiesIniConfigTests)
	endif()
endif()


SET(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
SET(CMAKE_MODULE_LINKER_FLAGS_RELEASE "${CMAKE_MODULE_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
SET(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
