include(FetchContent)

# ------------------------------------------------------------------------------
# Options
# ------------------------------------------------------------------------------
option(AL_USE_BUNDLED_LUA
       "Download & build Lua in-tree instead of using an installed copy"
       OFF)
option(AL_USE_BUNDLED_NAPPGUI
       "Download & build NappGUI in-tree instead of using an installed copy"
       OFF)

if(MSVC)
    set(AL_USE_BUNDLED_LUA ON CACHE BOOL "Download & build Lua in-tree for MSVC" FORCE)
    set(AL_USE_BUNDLED_NAPPGUI ON CACHE BOOL "Download & build NappGUI in-tree for MSVC" FORCE)
endif()

# ------------------------------------------------------------------------------
# Lua
# ------------------------------------------------------------------------------

if(NOT AL_USE_BUNDLED_LUA)
    find_package(Lua REQUIRED )
endif()
if (Lua_FOUND)
    message("Lua found...")
    set(LUA_LIBRARIES ${LUA_LIBRARIES} PARENT_SCOPE)
    set(LUA_INCLUDE_DIR ${LUA_INCLUDE_DIR} PARENT_SCOPE)
else()
    # Fetch Lua from the official repository
    FetchContent_Declare(
        lua
        GIT_REPOSITORY https://github.com/lua/lua.git
        GIT_TAG v5.4.8
        OVERRIDE_FIND_PACKAGE
    )
    add_subdirectory(lua)
    set(LUA_INCLUDE_DIR "${LUA_INCLUDE_DIR}" PARENT_SCOPE)
    set(LUA_LIBRARIES "${LUA_LIBRARIES}" PARENT_SCOPE)
endif()

# ------------------------------------------------------------------------------
# NappGUI
# ------------------------------------------------------------------------------

if(AL_USE_BUNDLED_NAPPGUI)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(CURL QUIET)
        if(NOT CURL_FOUND OR NOT CURL_INCLUDE_DIRS)
            message(FATAL_ERROR
                "Bundled NAppGUI requires libcurl development files. "
                "On Debian or Raspberry Pi OS, install them with: sudo apt install libcurl4-openssl-dev")
        endif()
    endif()

    message("Fetching NappGUI...")
    if(MSVC)
        set(nappgui_patch PATCH_COMMAND ${CMAKE_COMMAND}
            -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/NAppGUIRuntime.cmake")
    elseif(MINGW AND CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
        set(nappgui_patch PATCH_COMMAND ${CMAKE_COMMAND}
            -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/NAppGUIMinGW.cmake")
    endif()
    FetchContent_Declare(
        nappgui_src
        GIT_REPOSITORY https://github.com/frang75/nappgui_src.git
        GIT_TAG v1.6.3
        ${nappgui_patch}
    )
    FetchContent_Populate(nappgui_src)

    # Where to build & install NAppGUI
    set(NAPPGUI_BUILD_DIR ${CMAKE_BINARY_DIR}/_nappgui_build)
    set(NAPPGUI_INSTALL_DIR ${CMAKE_BINARY_DIR}/_nappgui_install)

    get_property(isMulti GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    set(nappgui_args)
    if(ANDROID AND AL_STATIC_LINKING)
        list(APPEND nappgui_args -DANDROID_STL=c++_static -DCMAKE_ANDROID_STL_TYPE=c++_static)
    endif()
    if(CMAKE_TOOLCHAIN_FILE)
        list(APPEND nappgui_args "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
    endif()
    if(CMAKE_GENERATOR_PLATFORM)
        list(APPEND nappgui_args -A "${CMAKE_GENERATOR_PLATFORM}")
    endif()
    if(CMAKE_GENERATOR_TOOLSET)
        list(APPEND nappgui_args -T "${CMAKE_GENERATOR_TOOLSET}")
    endif()
    if(CMAKE_GENERATOR_INSTANCE)
        list(APPEND nappgui_args "-DCMAKE_GENERATOR_INSTANCE=${CMAKE_GENERATOR_INSTANCE}")
    endif()
    if(MSVC)
        list(APPEND nappgui_args -DCMAKE_POLICY_DEFAULT_CMP0091=NEW
            "-DCMAKE_MSVC_RUNTIME_LIBRARY=${CMAKE_MSVC_RUNTIME_LIBRARY}")
        if(NOT CMAKE_GENERATOR MATCHES "Visual Studio")
            list(APPEND nappgui_args "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
                "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}")
        endif()
    endif()
    if(NOT isMulti)
        list(APPEND nappgui_args "-DCMAKE_BUILD_TYPE=${CMAKE_BUILD_TYPE}")
    elseif(MSVC)
        # The SDK installs every configuration into the same lib directory.
        string(REPLACE ";" "\\;" config_types "${CMAKE_CONFIGURATION_TYPES}")
        list(APPEND nappgui_args "-DCMAKE_CONFIGURATION_TYPES=${config_types}")
        foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
            if(NOT config STREQUAL "Release")
                string(TOUPPER "${config}" config_upper)
                list(APPEND nappgui_args "-DCMAKE_${config_upper}_POSTFIX=_${config}")
            endif()
        endforeach()
    endif()

    # Configure + build + install NAppGUI
    execute_process(
        COMMAND ${CMAKE_COMMAND}
            -S ${nappgui_src_SOURCE_DIR}
            -B ${NAPPGUI_BUILD_DIR}
            -DCMAKE_INSTALL_PREFIX=${NAPPGUI_INSTALL_DIR}
            -DNAPPGUI_DEMO=OFF
            -DNAPPGUI_WEB=OFF
            -G "${CMAKE_GENERATOR}" ${nappgui_args}
        RESULT_VARIABLE result
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Failed to configure NAppGUI")
    endif()

    if(isMulti AND MSVC)
        set(nappgui_configs ${CMAKE_CONFIGURATION_TYPES})
    else()
        set(nappgui_configs Release)
    endif()
    foreach(config IN LISTS nappgui_configs)
        execute_process(
            COMMAND ${CMAKE_COMMAND} --build ${NAPPGUI_BUILD_DIR} --target install --config ${config}
            RESULT_VARIABLE result
        )
        if(NOT result EQUAL 0)
            message(FATAL_ERROR "Failed to build NAppGUI")
        endif()
    endforeach()

    set(nappgui_DIR "${NAPPGUI_INSTALL_DIR}/cmake")
    set(nappgui_DIR "${nappgui_DIR}" PARENT_SCOPE)
endif()

find_package(nappgui REQUIRED)

set(NAPPGUI_INCLUDE_PATH ${NAPPGUI_INCLUDE_PATH} PARENT_SCOPE)
set(NAPPGUI_LIBRARIES ${NAPPGUI_LIBRARIES} PARENT_SCOPE)
set(NAPPGUI_ROOT_PATH ${NAPPGUI_ROOT_PATH} PARENT_SCOPE)
set(NAPPGUI_NRC ${NAPPGUI_NRC} PARENT_SCOPE)
