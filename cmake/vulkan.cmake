# What the Vulkan backend (port/render/vk, docs/VULKAN.md) is built with: Vulkan's headers (the target
# Vulkan::Headers) and glslang (ST_GLSLANG), which compiles the shaders. Nothing of it is needed to run the program.
#
# Installed ones are used when CMake finds them (the Vulkan SDK, a distribution's packages). Otherwise:
#   Windows: the releases pinned here are fetched into the build directory, checked against their SHA-256
#            (ST_VULKAN_HEADERS_ARCHIVE and ST_GLSLANG_ARCHIVE name local copies instead);
#   Linux:   the backend is left out with a status line (ST_VULKAN set to OFF), or with ST_REQUIRE_VULKAN, which
#            CI and the packages set, the configuration stops.
set(ST_VULKAN_HEADERS_VERSION 1.3.275) # (as packaging/appimage/Containerfile)
set(ST_GLSLANG_VERSION 16.7.0)
set(ST_VULKAN_HEADERS_ARCHIVE "" CACHE FILEPATH "A local copy of the pinned Vulkan headers' archive (Windows)")
set(ST_GLSLANG_ARCHIVE "" CACHE FILEPATH "A local copy of the pinned glslang archive (Windows)")
option(ST_REQUIRE_VULKAN "Stop when the Vulkan backend cannot be built, instead of leaving it out" OFF)

# NAME's archive (URL, or the local copy LOCAL) extracted to DIR, unless it is there already
function(st_vulkan_fetch name url hash local dir)
    if(EXISTS ${dir}/.complete)
        return()
    endif()
    set(archive "${local}")
    if(NOT archive)
        get_filename_component(file ${url} NAME)
        set(archive ${CMAKE_BINARY_DIR}/_deps/${name}-${file})
        message(STATUS "Downloading ${name}")
        file(DOWNLOAD ${url} ${archive} TLS_VERIFY ON STATUS status)
        list(GET status 0 code)
        if(NOT code EQUAL 0)
            message(FATAL_ERROR "Cannot download ${name} (${status}): install the Vulkan SDK, name a local copy "
                "(cmake/vulkan.cmake), or -DST_VULKAN=OFF for a build with OpenGL only")
        endif()
    endif()
    file(SHA256 ${archive} got)
    if(NOT got STREQUAL hash)
        message(FATAL_ERROR "${archive} is not the pinned ${name}: SHA-256 ${got}, not ${hash}")
    endif()
    file(REMOVE_RECURSE ${dir})
    file(ARCHIVE_EXTRACT INPUT ${archive} DESTINATION ${dir})
    file(TOUCH ${dir}/.complete)
endfunction()

find_package(VulkanHeaders CONFIG QUIET)
if(NOT TARGET Vulkan::Headers)
    find_package(Vulkan QUIET) # (CMake's FindVulkan: Vulkan::Headers where only the headers are found)
endif()
find_program(ST_GLSLANG NAMES glslangValidator glslang)

if(WIN32 AND NOT TARGET Vulkan::Headers)
    set(dir ${CMAKE_BINARY_DIR}/_deps/vulkan-headers-${ST_VULKAN_HEADERS_VERSION})
    st_vulkan_fetch("Vulkan headers ${ST_VULKAN_HEADERS_VERSION}"
        https://github.com/KhronosGroup/Vulkan-Headers/archive/refs/tags/v${ST_VULKAN_HEADERS_VERSION}.tar.gz
        7161da645dbd33fd4ea61eec08e0d77389a640010acbf4afc00234f84df9b314 "${ST_VULKAN_HEADERS_ARCHIVE}" ${dir})
    add_library(Vulkan::Headers INTERFACE IMPORTED)
    set_target_properties(Vulkan::Headers PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES ${dir}/Vulkan-Headers-${ST_VULKAN_HEADERS_VERSION}/include)
endif()
if(CMAKE_HOST_WIN32 AND NOT ST_GLSLANG)
    set(dir ${CMAKE_BINARY_DIR}/_deps/glslang-${ST_GLSLANG_VERSION})
    st_vulkan_fetch("glslang ${ST_GLSLANG_VERSION}"
        https://github.com/KhronosGroup/glslang/releases/download/${ST_GLSLANG_VERSION}/glslang-${ST_GLSLANG_VERSION}-windows-x86_64-release.zip
        33ac52645145fe2f31f4d7bd451d9b5b8843a38d43efb8945aab49cc9fe28ae1 "${ST_GLSLANG_ARCHIVE}" ${dir})
    find_program(ST_GLSLANG NAMES glslang PATHS ${dir}/bin NO_DEFAULT_PATH)
endif()

if(NOT TARGET Vulkan::Headers OR NOT ST_GLSLANG)
    if(ST_REQUIRE_VULKAN)
        message(FATAL_ERROR "Vulkan backend: needs Vulkan's headers and glslangValidator (ST_REQUIRE_VULKAN)")
    endif()
    message(STATUS "Vulkan backend: off (needs Vulkan's headers and glslangValidator)")
    set(ST_VULKAN OFF)
endif()
