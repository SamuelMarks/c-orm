cmake_minimum_required(VERSION 3.15...4.0)

foreach(_pol CMP0069 CMP0077 CMP0079 CMP0091 CMP0092 CMP0126 CMP0135 CMP0141)
    if(POLICY ${_pol})
        cmake_policy(SET ${_pol} NEW)
        set(CMAKE_POLICY_DEFAULT_${_pol} NEW)
    endif()
endforeach()

# Cross-compilation guards before project()
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows" OR CMAKE_SYSTEM_NAME STREQUAL "DOS")
        set(CMAKE_OSX_ARCHITECTURES "")
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
        set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    endif()
    list(APPEND CMAKE_IGNORE_PATH "/Volumes/OEMDRV")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
    if(NOT DEFINED VCPKG_TARGET_TRIPLET)
        if(BUILD_SHARED_LIBS)
            set(VCPKG_TARGET_TRIPLET "x64-windows" CACHE STRING "")
        else()
            set(VCPKG_TARGET_TRIPLET "x64-windows-static" CACHE STRING "")
        endif()
    endif()
endif()

if(APPLE AND NOT CMAKE_SYSTEM_NAME STREQUAL "Windows" AND NOT CMAKE_SYSTEM_NAME STREQUAL "DOS")
    if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET OR "${CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL "")
        set(_c_orm_host_arch "${CMAKE_HOST_SYSTEM_PROCESSOR}")
        if("${_c_orm_host_arch}" STREQUAL "")
            execute_process(
                COMMAND uname -m
                OUTPUT_VARIABLE _c_orm_host_arch
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET
            )
        endif()
        if(_c_orm_host_arch MATCHES "arm64|aarch64")
            set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment version")
        else()
            set(CMAKE_OSX_DEPLOYMENT_TARGET "10.10" CACHE STRING "Minimum OS X deployment version")
        endif()
        unset(_c_orm_host_arch)
    endif()
endif()

project(c-orm VERSION 0.1.0 LANGUAGES C)

if(DEFINED PROJECT_IS_TOP_LEVEL)
    set(C_ORM_IS_TOP_LEVEL "${PROJECT_IS_TOP_LEVEL}")
elseif(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(C_ORM_IS_TOP_LEVEL TRUE)
else()
    set(C_ORM_IS_TOP_LEVEL FALSE)
endif()

set(_C_ORM_IS_DOS FALSE)
if(CMAKE_SYSTEM_NAME STREQUAL "DOS")
    set(_C_ORM_IS_DOS TRUE)
    if(NOT DEFINED CMAKE_INSTALL_LIBDIR)
        set(CMAKE_INSTALL_LIBDIR "lib" CACHE PATH "Object code libraries")
    endif()
endif()

if(MSVC AND CMAKE_HOST_UNIX)
    set(CMAKE_INCLUDE_SYSTEM_FLAG_C "-I")
endif()

include(GNUInstallDirs)

# ==============================================================================
# 1. Strip CLI Coverage Flags From Directory Scope (Prevent Subproject Leakage)
# ==============================================================================
set(_C_ORM_CLI_HAD_COVERAGE FALSE)
if(C_ORM_IS_TOP_LEVEL
   AND "${CMAKE_C_FLAGS};${CMAKE_C_FLAGS_DEBUG};${CMAKE_EXE_LINKER_FLAGS};${CMAKE_SHARED_LINKER_FLAGS}"
       MATCHES "(--coverage|-fprofile-arcs|-ftest-coverage)")
    set(_C_ORM_CLI_HAD_COVERAGE TRUE)
endif()

foreach(_cov_var
    CMAKE_C_FLAGS CMAKE_C_FLAGS_DEBUG CMAKE_C_FLAGS_RELEASE
    CMAKE_C_FLAGS_RELWITHDEBINFO CMAKE_C_FLAGS_MINSIZEREL
    CMAKE_EXE_LINKER_FLAGS CMAKE_EXE_LINKER_FLAGS_DEBUG
    CMAKE_SHARED_LINKER_FLAGS CMAKE_SHARED_LINKER_FLAGS_DEBUG)
    if(DEFINED ${_cov_var})
        string(REGEX REPLACE "(--coverage|-fprofile-arcs|-ftest-coverage)" "" ${_cov_var} "${${_cov_var}}")
    endif()
endforeach()

# Acknowledge optional c-ci matrix variables without unused-CLI warnings
foreach(_ci_var CMAKE_BUILD_TYPE CDD_CHARSET CDD_CRT_LINKAGE CDD_DEPS CDD_LTO CDD_MSVC_RTC CDD_THREADING)
    if(DEFINED ${_ci_var})
        set(_c_orm_ignore "${${_ci_var}}")
    endif()
endforeach()
unset(_c_orm_ignore)

# ==============================================================================
# 2. Project Options
# ==============================================================================
if(_C_ORM_IS_DOS)
    set(_c_orm_default_charset "ANSI")
    set(_c_orm_default_threading OFF)
else()
    set(_c_orm_default_charset "UNICODE")
    set(_c_orm_default_threading ON)
endif()

if(DEFINED CDD_CHARSET AND NOT "${CDD_CHARSET}" STREQUAL "")
    set(_c_orm_default_charset "${CDD_CHARSET}")
endif()
if(DEFINED CDD_THREADING AND NOT _C_ORM_IS_DOS)
    if(CDD_THREADING STREQUAL "OFF" OR CDD_THREADING STREQUAL "Single-threaded" OR NOT CDD_THREADING)
        set(_c_orm_default_threading OFF)
    else()
        set(_c_orm_default_threading ON)
    endif()
endif()

set(_c_orm_default_rtc "OFF")
if(DEFINED CDD_MSVC_RTC AND NOT "${CDD_MSVC_RTC}" STREQUAL "" AND NOT "${CDD_MSVC_RTC}" STREQUAL "OFF")
    string(REGEX REPLACE "^/?RTC" "" _c_orm_default_rtc "${CDD_MSVC_RTC}")
endif()

set(_c_orm_default_lto OFF)
if((DEFINED CMAKE_INTERPROCEDURAL_OPTIMIZATION AND CMAKE_INTERPROCEDURAL_OPTIMIZATION)
   OR (DEFINED CDD_LTO AND CDD_LTO))
    set(_c_orm_default_lto ON)
endif()

set(C_ORM_CRT_LINKAGE "" CACHE STRING "CRT Linkage (static/dynamic)")
set_property(CACHE C_ORM_CRT_LINKAGE PROPERTY STRINGS "" "static" "dynamic" "Static" "Shared")
set(C_ORM_CHARSET "${_c_orm_default_charset}" CACHE STRING "Character set (UNICODE/ANSI)")
set_property(CACHE C_ORM_CHARSET PROPERTY STRINGS "UNICODE" "ANSI")
option(C_ORM_THREADING "Enable multi-threading" ${_c_orm_default_threading})
set(C_ORM_MSVC_RTC "${_c_orm_default_rtc}" CACHE STRING "MSVC Runtime Checks (OFF, 1, s, u)")
set_property(CACHE C_ORM_MSVC_RTC PROPERTY STRINGS "OFF" "1" "s" "u")
option(C_ORM_LTO "Enable Link-Time Optimization (IPO)" ${_c_orm_default_lto})
option(C_ORM_COVERAGE "Enable code coverage instrumentation" OFF)

set(_c_orm_default_testing "${C_ORM_IS_TOP_LEVEL}")
if(DEFINED C_ORM_BUILD_TESTING)
    set(_c_orm_default_testing "${C_ORM_BUILD_TESTING}")
elseif(DEFINED C_ORM_TESTING)
    set(_c_orm_default_testing "${C_ORM_TESTING}")
endif()
set(_c_orm_default_nondos_top FALSE)
if(C_ORM_IS_TOP_LEVEL AND NOT _C_ORM_IS_DOS)
    set(_c_orm_default_nondos_top TRUE)
endif()

option(C_ORM_TESTING "Build tests" ${_c_orm_default_testing})
option(C_ORM_BUILD_TESTING "Build tests" ${C_ORM_TESTING})
option(C_ORM_BUILD_TESTS "Build tests" ${C_ORM_BUILD_TESTING})
option(C_ORM_ENABLE_TEST_ALLOCATOR "Enable fault-injection test allocator hooks" ${C_ORM_BUILD_TESTS})
option(C_ORM_BUILD_BENCHMARKS "Build benchmarks" OFF)
option(C_ORM_BUILD_EXAMPLES "Build examples" ${_c_orm_default_nondos_top})
option(C_ORM_BUILD_CLI "Build c-orm-cli executable" ${_c_orm_default_nondos_top})
option(C_ORM_INSTALL "Generate install and packaging rules" ${C_ORM_IS_TOP_LEVEL})

if(_C_ORM_IS_DOS)
    set(_c_orm_default_sqlite "OFF")
    set(_c_orm_default_odbc OFF)
else()
    set(_c_orm_default_sqlite "LINKED")
    set(_c_orm_default_odbc ON)
endif()

set(C_ORM_SQLITE "${_c_orm_default_sqlite}" CACHE STRING "Enable SQLite driver (LINKED, DYNAMIC, OFF)")
set(C_ORM_POSTGRESQL "OFF" CACHE STRING "Enable PostgreSQL driver (LINKED, DYNAMIC, OFF)")
set(C_ORM_MYSQL "OFF" CACHE STRING "Enable MySQL driver (LINKED, DYNAMIC, OFF)")
foreach(_db_opt C_ORM_SQLITE C_ORM_POSTGRESQL C_ORM_MYSQL)
    set_property(CACHE ${_db_opt} PROPERTY STRINGS "LINKED" "DYNAMIC" "OFF")
endforeach()
option(C_ORM_ENABLE_ODBC "Enable Generic ODBC driver support" ${_c_orm_default_odbc})
option(C_ORM_ENABLE_DB2 "Enable IBM Db2 CLI/ODBC driver support" ${_c_orm_default_odbc})
option(C_ORM_ENABLE_COPYBOOK "Enable COBOL Copybook parser and codegen" ON)
option(C_ORM_LINK_ODBC "Directly link against system/vcpkg ODBC library instead of runtime dlopen/LoadLibrary" OFF)
option(C_ORM_LINK_DB2 "Directly link against IBM Db2 CLI library (libdb2) when IBM_DB_HOME is present" OFF)

if(EMSCRIPTEN)
    set(C_ORM_POSTGRESQL "OFF" CACHE STRING "Enable PostgreSQL driver (LINKED, DYNAMIC, OFF)" FORCE)
    set(C_ORM_MYSQL "OFF" CACHE STRING "Enable MySQL driver (LINKED, DYNAMIC, OFF)" FORCE)
    set(C_ORM_SQLITE "LINKED" CACHE STRING "Enable SQLite driver (LINKED, DYNAMIC, OFF)" FORCE)
    set(HTTP_ONLY ON CACHE BOOL "Only build HTTP client/server (no OpenSSL)" FORCE)
endif()

if(CMAKE_CROSSCOMPILING AND CMAKE_SYSTEM_NAME STREQUAL "Windows")
    find_program(LLVM_NM_PATH NAMES llvm-nm PATHS /opt/homebrew/opt/llvm/bin /opt/homebrew/bin /usr/local/bin NO_DEFAULT_PATH)
    if(LLVM_NM_PATH)
        set(CMAKE_NM "${LLVM_NM_PATH}" CACHE FILEPATH "Path to llvm-nm" FORCE)
    endif()
endif()

# ==============================================================================
# 3. Toolchain Detection & Target-Scoped Compiler/Linker Configuration
# ==============================================================================
set(_C_ORM_IS_MSVC_FRONTEND FALSE)
set(_C_ORM_IS_GNU_FRONTEND FALSE)
set(_C_ORM_IS_WATCOM FALSE)
set(_C_ORM_IS_WATCOM_16 FALSE)

if(CMAKE_C_COMPILER_ID MATCHES "Watcom")
    set(_C_ORM_IS_WATCOM TRUE)
    get_filename_component(_c_orm_ow_cc "${CMAKE_C_COMPILER}" NAME)
    if(_c_orm_ow_cc MATCHES "^wcl(\\.exe)?$"
       OR CMAKE_SYSTEM_PROCESSOR STREQUAL "I86"
       OR (DEFINED CMAKE_SIZEOF_VOID_P AND CMAKE_SIZEOF_VOID_P EQUAL 2))
        set(_C_ORM_IS_WATCOM_16 TRUE)
    endif()
    unset(_c_orm_ow_cc)
elseif(MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set(_C_ORM_IS_MSVC_FRONTEND TRUE)
elseif(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang|ARMClang|LCC"
       OR CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "GNU")
    set(_C_ORM_IS_GNU_FRONTEND TRUE)
endif()

# Ensure uniform Large Memory Model (-ml) across all 16-bit DOS subprojects
if(C_ORM_IS_TOP_LEVEL AND _C_ORM_IS_WATCOM_16)
    string(REGEX REPLACE "(^| )-m[smch]( |$)" "\\1-ml\\2" CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
    if(NOT CMAKE_C_FLAGS MATCHES "(^| )-m[lh]( |$)")
        string(APPEND CMAKE_C_FLAGS " -ml")
    endif()
    string(REGEX REPLACE "(^| )-zc( |$)" " " CMAKE_C_FLAGS "${CMAKE_C_FLAGS}")
    string(REPLACE "-d2" "-d0" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REPLACE "-od" "-os" CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG}")
    string(REPLACE "debug all" "" CMAKE_EXE_LINKER_FLAGS_DEBUG "${CMAKE_EXE_LINKER_FLAGS_DEBUG}")
endif()

set(_C_ORM_RTC_FLAG "")
if(_C_ORM_IS_MSVC_FRONTEND AND NOT "${C_ORM_MSVC_RTC}" STREQUAL "OFF" AND NOT "${C_ORM_MSVC_RTC}" STREQUAL "")
    string(REGEX REPLACE "^/?RTC" "" _c_orm_rtc_clean "${C_ORM_MSVC_RTC}")
    set(_C_ORM_RTC_FLAG "/RTC${_c_orm_rtc_clean}")
    if(C_ORM_IS_TOP_LEVEL)
        foreach(_flag_var
            CMAKE_C_FLAGS CMAKE_C_FLAGS_DEBUG CMAKE_C_FLAGS_RELEASE
            CMAKE_C_FLAGS_MINSIZEREL CMAKE_C_FLAGS_RELWITHDEBINFO)
            if(DEFINED ${_flag_var})
                string(REGEX REPLACE "([/-]RTC[1csu]+|[/-]O(1|2|x|b1|b2)|[/-]GL)" "" ${_flag_var} "${${_flag_var}}")
            endif()
        endforeach()
    endif()
endif()

set(_C_ORM_MSVC_RUNTIME_LIBRARY "")
set(_C_ORM_MSVC_DEBUG_FORMAT "")
set(_C_ORM_DEP_CRT_LINKAGE "Shared")
if(MSVC)
    string(TOUPPER "${C_ORM_CRT_LINKAGE}" _c_orm_crt_upper)
    if(_c_orm_crt_upper STREQUAL "" AND DEFINED CDD_CRT_LINKAGE AND NOT "${CDD_CRT_LINKAGE}" STREQUAL "")
        string(TOUPPER "${CDD_CRT_LINKAGE}" _c_orm_crt_upper)
    endif()

    if(_c_orm_crt_upper STREQUAL "STATIC" OR _c_orm_crt_upper STREQUAL "MT")
        set(_C_ORM_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        set(_C_ORM_DEP_CRT_LINKAGE "Static")
    elseif(_c_orm_crt_upper STREQUAL "DYNAMIC" OR _c_orm_crt_upper STREQUAL "SHARED" OR _c_orm_crt_upper STREQUAL "MD")
        set(_C_ORM_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
        set(_C_ORM_DEP_CRT_LINKAGE "Shared")
    elseif(DEFINED CMAKE_MSVC_RUNTIME_LIBRARY AND NOT "${CMAKE_MSVC_RUNTIME_LIBRARY}" STREQUAL "")
        set(_C_ORM_MSVC_RUNTIME_LIBRARY "${CMAKE_MSVC_RUNTIME_LIBRARY}")
        if(NOT CMAKE_MSVC_RUNTIME_LIBRARY MATCHES "DLL")
            set(_C_ORM_DEP_CRT_LINKAGE "Static")
        endif()
    else()
        set(_C_ORM_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
    endif()

    if(DEFINED CMAKE_MSVC_DEBUG_INFORMATION_FORMAT AND NOT "${CMAKE_MSVC_DEBUG_INFORMATION_FORMAT}" STREQUAL "")
        set(_C_ORM_MSVC_DEBUG_FORMAT "${CMAKE_MSVC_DEBUG_INFORMATION_FORMAT}")
    elseif(C_ORM_IS_TOP_LEVEL AND NOT MSVC_VERSION LESS 1600 AND NOT CMAKE_GENERATOR MATCHES "Visual Studio 8 2005")
        set(_C_ORM_MSVC_DEBUG_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:Embedded>")
    endif()

    if(MSVC_VERSION LESS 1600 AND C_ORM_IS_TOP_LEVEL)
        file(GLOB _msvc80_dbg_crt "$ENV{VCINSTALLDIR}/redist/Debug_NonRedist/x86/Microsoft.VC80.DebugCRT/*")
        if(_msvc80_dbg_crt)
            file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
            file(COPY ${_msvc80_dbg_crt} DESTINATION "${PROJECT_BINARY_DIR}/bin")
        endif()
    endif()
endif()

# Per-target IPO/LTO detection (including Linux Clang lld support)
set(_C_ORM_IPO_SUPPORTED FALSE)
set(_C_ORM_USE_LLD FALSE)
if(C_ORM_LTO
   AND "${_C_ORM_RTC_FLAG}" STREQUAL ""
   AND NOT _C_ORM_IS_WATCOM
   AND NOT _C_ORM_IS_DOS
   AND NOT (APPLE AND CMAKE_C_COMPILER_ID STREQUAL "GNU"))
    if(CMAKE_C_COMPILER_ID STREQUAL "Clang" AND NOT APPLE AND NOT MSVC AND NOT WIN32)
        find_program(_c_orm_lld_prog NAMES ld.lld lld)
        if(_c_orm_lld_prog)
            set(_C_ORM_USE_LLD TRUE)
        endif()
    endif()
    include(CheckIPOSupported)
    if(_C_ORM_USE_LLD)
        set(_saved_exe_lf "${CMAKE_EXE_LINKER_FLAGS}")
        set(_saved_sh_lf "${CMAKE_SHARED_LINKER_FLAGS}")
        string(APPEND CMAKE_EXE_LINKER_FLAGS " -fuse-ld=lld")
        string(APPEND CMAKE_SHARED_LINKER_FLAGS " -fuse-ld=lld")
    endif()
    check_ipo_supported(RESULT _C_ORM_IPO_SUPPORTED OUTPUT _C_ORM_IPO_ERROR LANGUAGES C)
    if(_C_ORM_USE_LLD)
        set(CMAKE_EXE_LINKER_FLAGS "${_saved_exe_lf}")
        set(CMAKE_SHARED_LINKER_FLAGS "${_saved_sh_lf}")
        unset(_saved_exe_lf)
        unset(_saved_sh_lf)
    endif()
    if(NOT _C_ORM_IPO_SUPPORTED)
        message(WARNING "IPO/LTO requested for c-orm, but not supported: ${_C_ORM_IPO_ERROR}")
    endif()
endif()

if(C_ORM_THREADING AND NOT WIN32 AND NOT EMSCRIPTEN AND NOT _C_ORM_IS_DOS AND NOT CMAKE_SYSTEM_NAME STREQUAL "WASI")
    set(THREADS_PREFER_PTHREAD_FLAG ON)
    find_package(Threads REQUIRED)
endif()

# Internal build-only INTERFACE target for compiler warnings and platform flags
add_library(c_orm_build_flags INTERFACE)

if(_C_ORM_IS_MSVC_FRONTEND)
    target_compile_options(c_orm_build_flags INTERFACE
        /W4
        $<$<BOOL:${C_ORM_IS_TOP_LEVEL}>:/WX>
        $<$<VERSION_GREATER_EQUAL:$<C_COMPILER_VERSION>,17.0>:/sdl>
        $<$<VERSION_GREATER_EQUAL:$<C_COMPILER_VERSION>,19.10>:/permissive->
    )
    target_link_options(c_orm_build_flags INTERFACE "/MANIFEST:NO")
    if(NOT "${_C_ORM_RTC_FLAG}" STREQUAL "")
        target_compile_options(c_orm_build_flags INTERFACE "/Od" "${_C_ORM_RTC_FLAG}")
    endif()
elseif(_C_ORM_IS_WATCOM)
    if(_C_ORM_IS_WATCOM_16)
        target_compile_options(c_orm_build_flags INTERFACE -ml -os -d0 -zm -zt=32)
    else()
        target_compile_options(c_orm_build_flags INTERFACE -zm -zc)
    endif()
    target_compile_options(c_orm_build_flags INTERFACE -w4 $<$<BOOL:${C_ORM_IS_TOP_LEVEL}>:-we>)
    target_compile_definitions(c_orm_build_flags INTERFACE __inline__=__inline)
elseif(_C_ORM_IS_GNU_FRONTEND)
    if(NOT "c_std_90" IN_LIST CMAKE_C_COMPILE_FEATURES)
        target_compile_options(c_orm_build_flags INTERFACE "$<$<COMPILE_LANGUAGE:C>:-ansi>")
    endif()
    target_compile_options(c_orm_build_flags INTERFACE
        -Wall
        -Wextra
        -pedantic
        -Wdeclaration-after-statement
        -Wmissing-prototypes
        -Wstrict-prototypes
        -Wold-style-definition
        -Wredundant-decls
        -Winit-self
        -Wvla
        -Wwrite-strings
        -Wshadow
        -Wundef
        -Wformat=2
        -Wformat-security
        -Wfloat-equal
        -Wpointer-arith
        -Wnested-externs
        -Wcast-qual
        -Wconversion
        -Wsign-conversion
        $<$<BOOL:${C_ORM_IS_TOP_LEVEL}>:-Werror>
    )
endif()

if(WIN32 OR MSVC)
    string(TOUPPER "${C_ORM_CHARSET}" _C_ORM_CHARSET_UPPER)
    if(_C_ORM_CHARSET_UPPER STREQUAL "UNICODE")
        target_compile_definitions(c_orm_build_flags INTERFACE UNICODE _UNICODE)
    elseif(_C_ORM_CHARSET_UPPER STREQUAL "ANSI" OR _C_ORM_CHARSET_UPPER STREQUAL "MBCS")
        target_compile_definitions(c_orm_build_flags INTERFACE _MBCS)
    endif()
endif()

if(EMSCRIPTEN)
    if(C_ORM_THREADING)
        target_compile_options(c_orm_build_flags INTERFACE -pthread)
        target_link_options(c_orm_build_flags INTERFACE -pthread)
    endif()
    target_compile_definitions(c_orm_build_flags INTERFACE CDD_NO_UCONTEXT=1)
    target_link_options(c_orm_build_flags INTERFACE
        "SHELL:-s STACK_SIZE=5MB"
        "SHELL:-s EMULATE_FUNCTION_POINTER_CASTS=1"
        -lidbfs.js
    )
endif()

if(C_ORM_IS_TOP_LEVEL AND (C_ORM_COVERAGE OR _C_ORM_CLI_HAD_COVERAGE))
    add_library(c_orm_coverage_flags INTERFACE)
    if(_C_ORM_IS_GNU_FRONTEND)
        target_compile_options(c_orm_coverage_flags INTERFACE --coverage)
        target_link_options(c_orm_coverage_flags INTERFACE --coverage)
    elseif(_C_ORM_IS_MSVC_FRONTEND)
        target_link_options(c_orm_coverage_flags INTERFACE /DEBUG)
    endif()
endif()

# ==============================================================================
# 4. DRY Target Configuration Helpers
# ==============================================================================
function(c_orm_apply_runtime_and_output_dirs target_name)
    if(MSVC)
        if(NOT "${_C_ORM_MSVC_RUNTIME_LIBRARY}" STREQUAL "")
            set_property(TARGET "${target_name}" PROPERTY MSVC_RUNTIME_LIBRARY "${_C_ORM_MSVC_RUNTIME_LIBRARY}")
        endif()
        if(POLICY CMP0141 AND NOT "${_C_ORM_MSVC_DEBUG_FORMAT}" STREQUAL "")
            set_property(TARGET "${target_name}" PROPERTY MSVC_DEBUG_INFORMATION_FORMAT "${_C_ORM_MSVC_DEBUG_FORMAT}")
        endif()
    endif()
    if(C_ORM_IS_TOP_LEVEL)
        set_target_properties("${target_name}" PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin"
            LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib"
            ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib"
        )
    endif()
endfunction()

function(c_orm_configure_target target_name)
    if(NOT TARGET "${target_name}")
        return()
    endif()
    get_target_property(_tgt_type "${target_name}" TYPE)
    if(_tgt_type STREQUAL "INTERFACE_LIBRARY")
        return()
    endif()

    target_link_libraries("${target_name}" PRIVATE "$<BUILD_INTERFACE:c_orm_build_flags>")
    if(TARGET c_orm_coverage_flags)
        target_link_libraries("${target_name}" PRIVATE "$<BUILD_INTERFACE:c_orm_coverage_flags>")
    endif()

    set_property(TARGET "${target_name}" PROPERTY LINKER_LANGUAGE C)

    if(NOT _C_ORM_IS_WATCOM
       AND (NOT DEFINED MSVC_VERSION OR MSVC_VERSION GREATER 1900)
       AND "c_std_90" IN_LIST CMAKE_C_COMPILE_FEATURES)
        set_target_properties("${target_name}" PROPERTIES
            C_STANDARD 90
            C_STANDARD_REQUIRED ON
            C_EXTENSIONS OFF
        )
    endif()

    if(_tgt_type MATCHES "^(STATIC_LIBRARY|SHARED_LIBRARY|OBJECT_LIBRARY)$")
        if(NOT WIN32 AND NOT CYGWIN AND NOT MINGW AND NOT _C_ORM_IS_WATCOM AND NOT _C_ORM_IS_DOS)
            set_property(TARGET "${target_name}" PROPERTY POSITION_INDEPENDENT_CODE ON)
        endif()
    endif()

    if(_C_ORM_IPO_SUPPORTED)
        set_property(TARGET "${target_name}" PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
        if(_C_ORM_USE_LLD AND _tgt_type MATCHES "^(EXECUTABLE|SHARED_LIBRARY|MODULE_LIBRARY)$")
            target_link_options("${target_name}" PRIVATE "-fuse-ld=lld")
        endif()
    endif()

    if(_C_ORM_IS_DOS AND _C_ORM_IS_WATCOM AND _tgt_type STREQUAL "EXECUTABLE")
        if(NOT CMAKE_EXE_LINKER_FLAGS MATCHES "stack=")
            if(_C_ORM_IS_WATCOM_16)
                target_link_options("${target_name}" PRIVATE "SHELL:option stack=16384")
            else()
                target_link_options("${target_name}" PRIVATE "SHELL:option stack=65536")
            endif()
        endif()
    endif()

    c_orm_apply_runtime_and_output_dirs("${target_name}")
endfunction()

function(c_orm_configure_dep_target target_name)
    if(NOT TARGET "${target_name}")
        return()
    endif()
    get_target_property(_is_aliased "${target_name}" ALIASED_TARGET)
    if(_is_aliased)
        return()
    endif()
    get_target_property(_inc "${target_name}" INTERFACE_INCLUDE_DIRECTORIES)
    if(_inc)
        set_target_properties("${target_name}" PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_inc}")
    endif()
    get_target_property(_is_imported "${target_name}" IMPORTED)
    get_target_property(_tgt_type "${target_name}" TYPE)
    if(_is_imported OR _tgt_type STREQUAL "INTERFACE_LIBRARY")
        return()
    endif()
    if(_tgt_type MATCHES "^(STATIC_LIBRARY|SHARED_LIBRARY|OBJECT_LIBRARY)$")
        if(NOT WIN32 AND NOT CYGWIN AND NOT MINGW AND NOT _C_ORM_IS_WATCOM AND NOT _C_ORM_IS_DOS)
            set_property(TARGET "${target_name}" PROPERTY POSITION_INDEPENDENT_CODE ON)
        endif()
    endif()
    if(EMSCRIPTEN AND C_ORM_THREADING)
        target_compile_options("${target_name}" PRIVATE -pthread)
        target_link_options("${target_name}" PRIVATE -pthread)
    endif()
    c_orm_apply_runtime_and_output_dirs("${target_name}")
endfunction()

function(c_orm_configure_library target_name)
    if(NOT TARGET "c-orm::${target_name}")
        add_library("c-orm::${target_name}" ALIAS "${target_name}")
    endif()
    c_orm_configure_target("${target_name}")
    set_target_properties("${target_name}" PROPERTIES
        WINDOWS_EXPORT_ALL_SYMBOLS ON
        VERSION "${PROJECT_VERSION}"
        SOVERSION "${PROJECT_VERSION_MAJOR}"
    )
    target_include_directories("${target_name}" PUBLIC
        "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    )
    target_compile_definitions("${target_name}" PUBLIC
        "$<$<STREQUAL:$<TARGET_PROPERTY:${target_name},TYPE>,SHARED_LIBRARY>:C_ORM_SHARED>"
    )
endfunction()

function(c_orm_add_executable target_name)
    cmake_parse_arguments(ARG "GREATEST" "TEST_NAME" "SOURCES;LIBS;INCLUDES;DEFINES;LINK_OPTIONS" ${ARGN})
    add_executable("${target_name}" ${ARG_SOURCES})
    c_orm_configure_target("${target_name}")
    target_link_libraries("${target_name}" PRIVATE c-orm ${ARG_LIBS})
    if(ARG_GREATEST)
        target_link_libraries("${target_name}" PRIVATE greatest::greatest)
        if(NOT _C_ORM_IS_DOS)
            target_compile_definitions("${target_name}" PRIVATE GREATEST_OOM_TRACK_SLOTS=4096)
        endif()
    endif()
    if(ARG_INCLUDES)
        target_include_directories("${target_name}" PRIVATE ${ARG_INCLUDES})
    endif()
    if(ARG_DEFINES)
        target_compile_definitions("${target_name}" PRIVATE ${ARG_DEFINES})
    endif()
    if(ARG_LINK_OPTIONS)
        target_link_options("${target_name}" PRIVATE ${ARG_LINK_OPTIONS})
    endif()
    if(ARG_TEST_NAME AND C_ORM_BUILD_TESTS)
        add_test(NAME "${ARG_TEST_NAME}" COMMAND "${target_name}")
    endif()
endfunction()

macro(c_orm_fetch_dep target_name dep_name local_dir git_repo)
    if(NOT TARGET ${target_name})
        string(TOUPPER "${dep_name}" _c_orm_dep_upper)
        string(REPLACE "-" "_" _c_orm_dep_upper_us "${_c_orm_dep_upper}")
        string(REPLACE "_" "-" _c_orm_dep_upper_hy "${_c_orm_dep_upper}")
        set(_c_orm_fc_alts
            "FETCHCONTENT_SOURCE_DIR_${_c_orm_dep_upper_us}"
            "FETCHCONTENT_SOURCE_DIR_${_c_orm_dep_upper_hy}")
        if("${dep_name}" STREQUAL "cfs")
            list(APPEND _c_orm_fc_alts "FETCHCONTENT_SOURCE_DIR_C_FS" "FETCHCONTENT_SOURCE_DIR_C-FS")
        endif()
        foreach(_c_orm_alt_var IN LISTS _c_orm_fc_alts)
            if(DEFINED ${_c_orm_alt_var}
               AND NOT "${${_c_orm_alt_var}}" STREQUAL ""
               AND (NOT DEFINED "FETCHCONTENT_SOURCE_DIR_${_c_orm_dep_upper}"
                    OR "${FETCHCONTENT_SOURCE_DIR_${_c_orm_dep_upper}}" STREQUAL ""))
                set("FETCHCONTENT_SOURCE_DIR_${_c_orm_dep_upper}" "${${_c_orm_alt_var}}")
            endif()
        endforeach()
        unset(_c_orm_fc_alts)
        unset(_c_orm_alt_var)

        set(_c_orm_local_src "")
        if(NOT C_ORM_FORCE_FETCH_MASTER
           AND NOT "${local_dir}" STREQUAL ""
           AND (NOT DEFINED "FETCHCONTENT_SOURCE_DIR_${_c_orm_dep_upper}"
                OR "${FETCHCONTENT_SOURCE_DIR_${_c_orm_dep_upper}}" STREQUAL ""))
            get_filename_component(_c_orm_real_proj_dir "${PROJECT_SOURCE_DIR}" REALPATH)
            foreach(_c_orm_cand
                "${PROJECT_SOURCE_DIR}/../${local_dir}"
                "${_c_orm_real_proj_dir}/../${local_dir}"
                "${PROJECT_SOURCE_DIR}/../${dep_name}"
                "${_c_orm_real_proj_dir}/../${dep_name}")
                if(EXISTS "${_c_orm_cand}/CMakeLists.txt")
                    get_filename_component(_c_orm_local_src "${_c_orm_cand}" REALPATH)
                    break()
                endif()
            endforeach()
            unset(_c_orm_real_proj_dir)
            unset(_c_orm_cand)
        endif()

        if(NOT "${_c_orm_local_src}" STREQUAL "")
            FetchContent_Declare(
                ${dep_name}
                SOURCE_DIR "${_c_orm_local_src}"
                ${ARGN}
            )
        else()
            FetchContent_Declare(
                ${dep_name}
                GIT_REPOSITORY "${git_repo}"
                GIT_TAG master
                ${ARGN}
            )
        endif()
        FetchContent_MakeAvailable(${dep_name})
        unset(_c_orm_local_src)
        unset(_c_orm_dep_upper)
        unset(_c_orm_dep_upper_us)
        unset(_c_orm_dep_upper_hy)
    endif()
    c_orm_configure_dep_target(${target_name})
endmacro()

# ==============================================================================
# 5. Dependencies (Local ../${PROJECT_NAME} first, fallback to GitHub master)
# ==============================================================================
foreach(_cs_var CDD_CHARSET CFS_CHARSET C_STR_SPAN_CHARSET)
    set(${_cs_var} "${C_ORM_CHARSET}" CACHE STRING "" FORCE)
endforeach()
if(C_ORM_THREADING)
    set(_c_orm_dep_threading "Multi-threaded")
    set(_c_orm_dep_threading_bool "ON")
else()
    set(_c_orm_dep_threading "Single-threaded")
    set(_c_orm_dep_threading_bool "OFF")
endif()
set(CDD_THREADING "${_c_orm_dep_threading_bool}" CACHE STRING "Threading for cdd" FORCE)
set(CFS_THREADING "${_c_orm_dep_threading}" CACHE STRING "Threading for c-fs" FORCE)
set(C_STR_SPAN_THREADING "${_c_orm_dep_threading_bool}" CACHE STRING "Threading for c-str-span" FORCE)
set(PARSON_THREADING "${_c_orm_dep_threading}" CACHE STRING "Threading for parson" FORCE)

if("${_C_ORM_RTC_FLAG}" STREQUAL "")
    set(_c_orm_dep_rtc "OFF")
else()
    string(REGEX REPLACE "^/" "" _c_orm_dep_rtc "${_C_ORM_RTC_FLAG}")
endif()
foreach(_rtc_var CDD_MSVC_RTC CFS_MSVC_RTC C_STR_SPAN_MSVC_RTC C89STRINGUTILS_MSVC_RTC)
    set(${_rtc_var} "${_c_orm_dep_rtc}" CACHE STRING "" FORCE)
endforeach()

foreach(_lto_var CFS_LTO C_STR_SPAN_LTO C89STRINGUTILS_LTO)
    set(${_lto_var} ${_C_ORM_IPO_SUPPORTED} CACHE BOOL "" FORCE)
endforeach()

if(MSVC)
    if(_C_ORM_DEP_CRT_LINKAGE STREQUAL "Static")
        set(C_CDD_STATIC_CRT ON CACHE BOOL "" FORCE)
    else()
        set(C_CDD_STATIC_CRT OFF CACHE BOOL "" FORCE)
    endif()
    foreach(_crt_var CDD_CRT_LINKAGE C_CDD_CRT_LINKAGE CFS_CRT_LINKAGE C_STR_SPAN_CRT_LINKAGE C89STRINGUTILS_CRT_LINKAGE)
        set(${_crt_var} "${_C_ORM_DEP_CRT_LINKAGE}" CACHE STRING "" FORCE)
    endforeach()
endif()

if(IS_SYMLINK "${PROJECT_BINARY_DIR}/_deps")
    get_filename_component(_c_orm_real_deps "${PROJECT_BINARY_DIR}/_deps" REALPATH)
    set(FETCHCONTENT_BASE_DIR "${_c_orm_real_deps}" CACHE PATH "FetchContent base dir" FORCE)
endif()

include(FetchContent)
set(FETCHCONTENT_UPDATES_DISCONNECTED ON CACHE BOOL "Don't update dependencies on reconfigure")
option(C_ORM_FORCE_FETCH_MASTER "Clear cached FETCHCONTENT_SOURCE_DIR_* overrides and refresh master" OFF)
if(C_ORM_FORCE_FETCH_MASTER)
    set(FETCHCONTENT_UPDATES_DISCONNECTED OFF CACHE BOOL "Don't update dependencies on reconfigure" FORCE)
    foreach(_dep CFS C_FS C-FS CDD_C CDD-C C89STRINGUTILS PARSON C_STR_SPAN C-STR-SPAN GREATEST SQLITE3)
        unset(FETCHCONTENT_UPDATES_DISCONNECTED_${_dep} CACHE)
        unset(FETCHCONTENT_SOURCE_DIR_${_dep} CACHE)
    endforeach()
endif()

set(_c_orm_had_build_testing FALSE)
if(DEFINED BUILD_TESTING)
    set(_c_orm_had_build_testing TRUE)
    set(_c_orm_saved_build_testing "${BUILD_TESTING}")
endif()
foreach(_sub_test_var
    BUILD_TESTING C_CDD_BUILD_TESTS CDD_BUILD_TESTS C_CDD_INSTALL
    CFS_BUILD_TESTS CFS_BUILD_TESTING CFS_INSTALL C_FS_BUILD_TESTS C_FS_BUILD_TESTING
    C_STR_SPAN_BUILD_TESTING C_STR_SPAN_INSTALL
    C89STRINGUTILS_BUILD_TESTING C89STRINGUTILS_INSTALL
    GREATEST_BUILD_TESTING PARSON_BUILD_TESTING)
    set(${_sub_test_var} OFF)
endforeach()

c_orm_fetch_dep(c_str_span c_str_span "c-str-span" "https://github.com/SamuelMarks/c-str-span.git")
c_orm_fetch_dep(c89stringutils c89stringutils "c89stringutils" "https://github.com/offscale/c89stringutils.git")
c_orm_fetch_dep(cfs cfs "c-fs" "https://github.com/SamuelMarks/c-fs.git")

if(C_ORM_BUILD_TESTS OR C_ORM_BUILD_BENCHMARKS)
    c_orm_fetch_dep(greatest greatest "greatest" "https://github.com/SamuelMarks/greatest.git")
    if(TARGET greatest AND NOT TARGET greatest::greatest)
        add_library(greatest::greatest ALIAS greatest)
    endif()
endif()

c_orm_fetch_dep(parson parson "" "https://github.com/SamuelMarks/parson.git" EXCLUDE_FROM_ALL)
if(TARGET parson)
    if(NOT TARGET parson::parson)
        add_library(parson::parson ALIAS parson)
    endif()
    if(DEFINED parson_SOURCE_DIR AND NOT "${parson_SOURCE_DIR}" STREQUAL "")
        target_include_directories(parson SYSTEM PUBLIC
            "$<BUILD_INTERFACE:${parson_SOURCE_DIR}>"
            "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
        )
    endif()
endif()

if(NOT TARGET c_cdd)
    if(C_CDD_INSTALL)
        foreach(_cdd_export_dep cfs cfs_build_flags c89stringutils c_str_span c_str_span_compiler_flags)
            if(TARGET ${_cdd_export_dep})
                get_target_property(_cdd_dep_imported ${_cdd_export_dep} IMPORTED)
                get_target_property(_cdd_dep_aliased ${_cdd_export_dep} ALIASED_TARGET)
                if(NOT _cdd_dep_imported AND NOT _cdd_dep_aliased)
                    install(TARGETS ${_cdd_export_dep}
                        EXPORT "c_cddTargets"
                        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
                        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
                        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
                        PUBLIC_HEADER DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
                    )
                endif()
            endif()
        endforeach()
    endif()
    set(c_orm_SOURCE_DIR "${PROJECT_SOURCE_DIR}")
endif()
c_orm_fetch_dep(c_cdd cdd_c "" "https://github.com/SamuelMarks/cdd-c.git")
if(MSVC AND NOT MSVC_VERSION LESS 1800 AND TARGET c_cdd)
    target_compile_options(c_cdd PRIVATE /FIstdbool.h)
endif()
if(EMSCRIPTEN)
    if(TARGET c_cdd_internal_flags)
        get_target_property(_cdd_int_lo c_cdd_internal_flags INTERFACE_LINK_OPTIONS)
        if(_cdd_int_lo)
            list(REMOVE_ITEM _cdd_int_lo "-sNODERAWFS=1" "-sSTACK_SIZE=524288")
            set_target_properties(c_cdd_internal_flags PROPERTIES INTERFACE_LINK_OPTIONS "${_cdd_int_lo}")
        endif()
        unset(_cdd_int_lo)
    endif()
    foreach(_cdd_cli_tgt cdd-c cdd-c-transform)
        if(TARGET ${_cdd_cli_tgt})
            target_link_options(${_cdd_cli_tgt} PRIVATE "-sNODERAWFS=1")
        endif()
    endforeach()
    if(TARGET c_cdd)
        target_compile_definitions(c_cdd PRIVATE CDD_NO_UCONTEXT=1)
    endif()
endif()

if(_c_orm_had_build_testing)
    set(BUILD_TESTING "${_c_orm_saved_build_testing}")
else()
    unset(BUILD_TESTING)
endif()

# ==============================================================================
# 6. Core Libraries: c-orm & c-orm-async
# ==============================================================================
if(_C_ORM_IS_DOS)
    set(_c_orm_lib_type STATIC)
else()
    set(_c_orm_lib_type)
endif()

add_library(c-orm ${_c_orm_lib_type}
    src/cdd_c_compat.c
    src/c_orm_fs.c
    src/c_orm_db.c
    src/c_orm_log.c
    src/c_orm_alloc.c
    src/c_orm_decimal.c
    src/c_orm_ebcdic.c
    src/c_orm_odbc_loader.c
    src/c_orm_odbc.c
    src/c_orm_odbc_stmt.c
    src/c_orm_odbc_catalog.c
    src/c_orm_db2.c
    src/c_orm_copybook.c
    src/c_orm_copybook_lex.c
    src/c_orm_copybook_wire.c
    src/c_orm_copybook_wire_unpack.c
    src/c_orm_copybook_codegen.c
    src/c_orm_copybook_codegen_reverse.c
    src/c_orm_string_builder.c
    src/c_orm_query_builder.c
    src/c_orm_arena.c
    src/c_orm_query_fluent.c
    src/c_orm_query_fluent_clauses.c
    src/c_orm_query_sql.c
    src/c_orm_api.c
    src/c_orm_api_hydrate.c
    src/c_orm_api_find.c
    src/c_orm_api_eager.c
    src/c_orm_api_crud.c
    src/c_orm_api_update_ext.c
    src/c_orm_api_batch.c
    src/c_orm_api_relations.c
    src/c_orm_api_reflection.c
    src/c_orm_cache.c
    src/c_orm_pool.c
    src/c_orm_sqlite.c
    src/c_orm_postgres.c
    src/c_orm_mysql.c
    src/c_orm_oauth2.c
    src/c_orm_oauth2_crypto.c
    src/c_orm_memory.c
    src/c_orm_memory_stmt.c
    src/c_orm_codegen.c
    src/c_orm_uuid.c
    src/c_orm_migrations.c
    src/c_orm_modality.c
    src/abstract_struct.c
    src/cdd_c_ir.c
    src/hydrate_router.c
    src/migration.c
    src/migration_runner.c
    src/orm_gen.c
    src/query_projection.c
    src/c_orm_c_to_sql.c
    src/c_orm_sql.c
    src/c_orm_sql_lexer.c
    src/c_orm_sql_to_c.c
)
c_orm_configure_library(c-orm)
target_include_directories(c-orm PRIVATE "${PROJECT_SOURCE_DIR}/src")

if(DEFINED cdd_c_SOURCE_DIR AND NOT "${cdd_c_SOURCE_DIR}" STREQUAL "")
    target_include_directories(c-orm SYSTEM PUBLIC
        "$<BUILD_INTERFACE:${cdd_c_SOURCE_DIR}/include>"
        "$<BUILD_INTERFACE:${cdd_c_SOURCE_DIR}/src>"
        "$<BUILD_INTERFACE:${cdd_c_BINARY_DIR}/src>"
    )
endif()

target_link_libraries(c-orm
    PUBLIC
        c_cdd
        c_str_span
    PRIVATE
        cfs
        c89stringutils
)

if(C_ORM_THREADING)
    if(TARGET Threads::Threads)
        target_link_libraries(c-orm PUBLIC Threads::Threads)
    endif()
else()
    target_compile_definitions(c-orm PUBLIC C_ORM_NO_THREADS)
endif()

if(C_ORM_ENABLE_TEST_ALLOCATOR)
    target_compile_definitions(c-orm PUBLIC C_ORM_TEST_ALLOCATOR)
endif()

add_library(c-orm-async ${_c_orm_lib_type} src/c_orm_async.c)
c_orm_configure_library(c-orm-async)
target_link_libraries(c-orm-async PUBLIC c-orm)

# ==============================================================================
# 7. Database Driver Backends (Target-Scoped)
# ==============================================================================
set(_c_orm_needs_dl FALSE)

foreach(_feat ODBC DB2 COPYBOOK)
    if(C_ORM_ENABLE_${_feat})
        target_compile_definitions(c-orm PUBLIC "C_ORM_ENABLE_${_feat}")
    endif()
endforeach()

if(C_ORM_LINK_ODBC)
    target_compile_definitions(c-orm PRIVATE C_ORM_LINK_ODBC)
    if(WIN32)
        target_link_libraries(c-orm PRIVATE odbc32)
    else()
        find_package(ODBC REQUIRED)
        target_link_libraries(c-orm PRIVATE ODBC::ODBC)
    endif()
elseif(C_ORM_ENABLE_ODBC OR C_ORM_ENABLE_DB2)
    set(_c_orm_needs_dl TRUE)
endif()

if(C_ORM_LINK_DB2)
    target_compile_definitions(c-orm PRIVATE C_ORM_LINK_DB2)
    if(DEFINED ENV{IBM_DB_HOME})
        target_link_directories(c-orm PRIVATE "$ENV{IBM_DB_HOME}/lib64" "$ENV{IBM_DB_HOME}/lib")
    endif()
    target_link_libraries(c-orm PRIVATE db2)
endif()

set(_c_orm_sqlite_target "")
if(C_ORM_SQLITE STREQUAL "LINKED")
    if(NOT (CMAKE_CROSSCOMPILING AND (CMAKE_SYSTEM_NAME STREQUAL "Windows" OR _C_ORM_IS_DOS) AND NOT DEFINED CMAKE_TOOLCHAIN_FILE))
        find_package(unofficial-sqlite3 CONFIG QUIET)
        if(NOT TARGET unofficial::sqlite3::sqlite3)
            find_package(SQLite3 QUIET)
        endif()
    endif()
    if(TARGET unofficial::sqlite3::sqlite3)
        set(_c_orm_sqlite_target unofficial::sqlite3::sqlite3)
    elseif(TARGET SQLite3::SQLite3)
        set(_c_orm_sqlite_target SQLite3::SQLite3)
    elseif(TARGET SQLite::SQLite3)
        set(_c_orm_sqlite_target SQLite::SQLite3)
    elseif(SQLite3_FOUND AND NOT "${SQLite3_LIBRARIES}" STREQUAL "")
        add_library(c_orm_sqlite_imported INTERFACE)
        target_include_directories(c_orm_sqlite_imported SYSTEM INTERFACE ${SQLite3_INCLUDE_DIRS})
        target_link_libraries(c_orm_sqlite_imported INTERFACE ${SQLite3_LIBRARIES})
        set(_c_orm_sqlite_target c_orm_sqlite_imported)
    else()
        FetchContent_Declare(sqlite3 URL https://www.sqlite.org/2024/sqlite-amalgamation-3450200.zip)
        if(NOT TARGET sqlite3)
            FetchContent_MakeAvailable(sqlite3)
        endif()
        if(NOT TARGET sqlite3)
            add_library(sqlite3 STATIC "${sqlite3_SOURCE_DIR}/sqlite3.c")
            target_include_directories(sqlite3 SYSTEM PUBLIC "$<BUILD_INTERFACE:${sqlite3_SOURCE_DIR}>")
            if(NOT C_ORM_THREADING)
                target_compile_definitions(sqlite3 PRIVATE SQLITE_THREADSAFE=0)
            endif()
            c_orm_configure_dep_target(sqlite3)
        endif()
        set(_c_orm_sqlite_target sqlite3)
    endif()
    target_compile_definitions(c-orm PUBLIC C_ORM_SQLITE_LINKED C_ORM_ENABLE_SQLITE)
    target_link_libraries(c-orm PRIVATE ${_c_orm_sqlite_target})
elseif(C_ORM_SQLITE STREQUAL "DYNAMIC")
    target_compile_definitions(c-orm PUBLIC C_ORM_SQLITE_DYNAMIC C_ORM_ENABLE_SQLITE)
    set(_c_orm_needs_dl TRUE)
endif()

if(C_ORM_POSTGRESQL STREQUAL "LINKED")
    find_package(PostgreSQL REQUIRED)
    target_compile_definitions(c-orm PUBLIC C_ORM_POSTGRESQL_LINKED C_ORM_ENABLE_POSTGRESQL)
    if(TARGET PostgreSQL::PostgreSQL)
        target_link_libraries(c-orm PRIVATE PostgreSQL::PostgreSQL)
    else()
        target_include_directories(c-orm SYSTEM PRIVATE ${PostgreSQL_INCLUDE_DIRS})
        target_link_libraries(c-orm PRIVATE ${PostgreSQL_LIBRARIES})
    endif()
elseif(C_ORM_POSTGRESQL STREQUAL "DYNAMIC")
    target_compile_definitions(c-orm PUBLIC C_ORM_POSTGRESQL_DYNAMIC C_ORM_ENABLE_POSTGRESQL)
    set(_c_orm_needs_dl TRUE)
endif()

if(C_ORM_MYSQL STREQUAL "LINKED")
    find_package(unofficial-libmariadb CONFIG REQUIRED)
    target_compile_definitions(c-orm PUBLIC C_ORM_MYSQL_LINKED C_ORM_ENABLE_MYSQL)
    target_link_libraries(c-orm PRIVATE unofficial::libmariadb)
elseif(C_ORM_MYSQL STREQUAL "DYNAMIC")
    target_compile_definitions(c-orm PUBLIC C_ORM_MYSQL_DYNAMIC C_ORM_ENABLE_MYSQL)
    set(_c_orm_needs_dl TRUE)
endif()

if(_c_orm_needs_dl AND NOT WIN32 AND NOT EMSCRIPTEN AND NOT _C_ORM_IS_DOS)
    target_link_libraries(c-orm PRIVATE ${CMAKE_DL_LIBS})
endif()

# ==============================================================================
# 8. CLI Executable (c-orm-cli)
# ==============================================================================
if((C_ORM_BUILD_CLI OR C_ORM_BUILD_TESTS) AND NOT _C_ORM_IS_DOS)
    set(_c_orm_cli_link_opts "")
    if(EMSCRIPTEN)
        list(APPEND _c_orm_cli_link_opts "SHELL:-s NODERAWFS=1")
    endif()
    c_orm_add_executable(c-orm-cli
        SOURCES src/c_orm_cli.c
        LINK_OPTIONS ${_c_orm_cli_link_opts}
    )

    if(WIN32 AND BUILD_SHARED_LIBS)
        add_custom_command(TARGET c-orm-cli POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:c-orm-cli> $<TARGET_FILE_DIR:c-orm-cli>
            COMMAND_EXPAND_LISTS
        )
        if(MSVC AND CMAKE_CROSSCOMPILING)
            get_filename_component(_msvc_bin_dir "${CMAKE_C_COMPILER}" DIRECTORY)
            get_filename_component(_msvc_root_dir "${_msvc_bin_dir}/../.." ABSOLUTE)
            file(GLOB _msvc_dbg_crt "${_msvc_root_dir}/VC/Redist/MSVC/*/debug_nonredist/x64/Microsoft.VC14*.DebugCRT/*.dll")
            file(GLOB _msvc_rel_crt "${_msvc_root_dir}/VC/Redist/MSVC/*/x64/Microsoft.VC14*.CRT/*.dll")
            file(GLOB _msvc_ucrt "${_msvc_root_dir}/Windows Kits/10/bin/*/x64/ucrt/*.dll")
            foreach(_crt_list _msvc_dbg_crt _msvc_rel_crt _msvc_ucrt)
                if(${_crt_list})
                    add_custom_command(TARGET c-orm-cli POST_BUILD
                        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${${_crt_list}} $<TARGET_FILE_DIR:c-orm-cli>
                    )
                endif()
            endforeach()
        elseif(MSVC)
            set(CMAKE_INSTALL_UCRT_LIBRARIES TRUE)
            set(CMAKE_INSTALL_DEBUG_LIBRARIES TRUE)
            include(InstallRequiredSystemLibraries)
            if(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
                add_custom_command(TARGET c-orm-cli POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} $<TARGET_FILE_DIR:c-orm-cli>
                )
            endif()
        endif()
    endif()
endif()

# ==============================================================================
# 9. Tests, Benchmarks, and Examples
# ==============================================================================
if(C_ORM_BUILD_TESTS)
    if(C_ORM_IS_TOP_LEVEL)
        set(BUILD_TESTING ON CACHE BOOL "Build the testing tree." FORCE)
        include(CTest)
    endif()
    enable_testing()
endif()

if(C_ORM_BUILD_TESTS OR C_ORM_BUILD_BENCHMARKS)
    add_subdirectory(tests/e2e)
endif()

if(C_ORM_BUILD_TESTS)
    c_orm_add_executable(c_orm_perfect
        SOURCES src/perfect.c
        TEST_NAME perfect
    )
    c_orm_add_executable(c_orm_standalone_fixtures
        GREATEST
        SOURCES tests/test_standalone_fixtures.c
        INCLUDES "${PROJECT_SOURCE_DIR}/tests"
        TEST_NAME standalone_fixtures
    )
    c_orm_add_executable(c_orm_legacy_cdd_db
        GREATEST
        SOURCES tests/test_legacy_cdd_db.c
        INCLUDES
            "${PROJECT_SOURCE_DIR}/src"
            "${PROJECT_SOURCE_DIR}/tests"
            "${PROJECT_SOURCE_DIR}/tests/e2e"
        TEST_NAME legacy_cdd_db
    )
endif()

if(C_ORM_BUILD_BENCHMARKS)
    c_orm_add_executable(c_orm_benchmarks
        GREATEST
        SOURCES tests/benchmarks/test_benchmarks.c
        LIBS e2e_models
        INCLUDES
            "${PROJECT_SOURCE_DIR}/tests"
            "${PROJECT_BINARY_DIR}/tests/e2e"
            "${PROJECT_BINARY_DIR}/tests/e2e/test_downloads"
        TEST_NAME benchmarks
    )
endif()

if(C_ORM_BUILD_EXAMPLES)
    foreach(_example blog relationships dashboard cobol_db2_ledger)
        set(_ex_libs "")
        if(_example STREQUAL "dashboard")
            set(_ex_libs c_cdd)
        endif()
        c_orm_add_executable("c_orm_example_${_example}"
            SOURCES "examples/${_example}.c"
            LIBS ${_ex_libs}
            TEST_NAME "example_${_example}"
        )
    endforeach()
endif()

# ==============================================================================
# 10. Installation, pkg-config, and Packaging
# ==============================================================================
if(C_ORM_INSTALL)
    if(C_ORM_BUILD_CLI AND TARGET c-orm-cli)
        install(TARGETS c-orm-cli RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif()

    install(TARGETS c-orm c-orm-async
        EXPORT c-orm-targets
        LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
        INCLUDES DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
    )
    install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/" DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

    set(_c_orm_pc_file "${PROJECT_BINARY_DIR}/c-orm.pc")
    file(WRITE "${_c_orm_pc_file}"
        "prefix=${CMAKE_INSTALL_PREFIX}\n"
        "exec_prefix=\${prefix}\n"
        "libdir=\${exec_prefix}/${CMAKE_INSTALL_LIBDIR}\n"
        "includedir=\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}\n\n"
        "Name: c-orm\n"
        "Description: Automated Object Relational Mapping for C89\n"
        "Version: ${PROJECT_VERSION}\n"
        "Libs: -L\${libdir} -lc-orm -lc-orm-async\n"
        "Cflags: -I\${includedir}\n"
    )
    install(FILES "${_c_orm_pc_file}" DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig")

    if(C_ORM_IS_TOP_LEVEL)
        set(CPACK_PACKAGE_NAME "c-orm")
        set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Automated Object Relational Mapping for C89")
        set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
        set(CPACK_PACKAGE_CONTACT "Samuel Marks")
        set(CPACK_GENERATOR "DEB;RPM")
        set(CPACK_DEBIAN_PACKAGE_DEPENDS "libc6 (>= 2.14)")
        set(CPACK_RPM_PACKAGE_REQUIRES "glibc >= 2.14")
        include(CPack)
    endif()
endif()
