# In the Windows branch NAppGUI 1.6.3 selects target flags using the host CPU.
set(path prj/NAppCompilers.cmake)
file(READ "${path}" original)
set(patched "${original}")
foreach(cpu IN ITEMS x86 AMD64 ARM64)
    string(REPLACE "\${CMAKE_HOST_SYSTEM_PROCESSOR} STREQUAL \"${cpu}\"" "CMAKE_SYSTEM_PROCESSOR STREQUAL \"${cpu}\"" patched "${patched}")
endforeach()
foreach(arch IN ITEMS x86 x64 arm64)
    string(REPLACE "set(CMAKE_HOST_ARCHITECTURE \"${arch}\")
        set(CMAKE_ARCHITECTURE \"${arch}\")"
        "set(CMAKE_HOST_ARCHITECTURE \"\${CMAKE_HOST_SYSTEM_PROCESSOR}\")
        set(CMAKE_ARCHITECTURE \"${arch}\")" patched "${patched}")
endforeach()
if(NOT patched STREQUAL original)
    file(WRITE "${path}" "${patched}")
endif()

# The tools sub-build produces a native Linux executable.
foreach(path IN ITEMS prj/NAppGenerateTools.cmake prj/nappgui-config.cmake)
    file(READ "${path}" original)
    string(REPLACE [=[nrc${CMAKE_EXECUTABLE_SUFFIX}]=] "nrc" patched "${original}")
    if(NOT patched STREQUAL original)
        file(WRITE "${path}" "${patched}")
    endif()
endforeach()

set(path prj/NAppGenerateTools.cmake)
file(READ "${path}" original)
if(NOT original MATCHES "DCMAKE_C_COMPILER=cc")
    string(REPLACE [=[${CMAKE_COMMAND} "-G" "${CMAKE_GENERATOR}"]=]
        [=[${CMAKE_COMMAND} "-G" "${CMAKE_GENERATOR}" -DCMAKE_C_COMPILER=cc -DCMAKE_CXX_COMPILER=c++]=]
        patched "${original}")
    file(WRITE "${path}" "${patched}")
endif()

# MinGW's Windows headers are lowercase on a case-sensitive filesystem.
file(GLOB sources src/*/win/*.c src/*/win/*.cpp src/*/win/*.ixx src/osapp/osmain_win.h)
foreach(path IN LISTS sources)
    file(READ "${path}" original)
    set(patched "${original}")
    foreach(header IN ITEMS Windows Commctrl Richedit ShlObj VersionHelpers WinInet)
        string(TOLOWER "${header}" lower)
        string(REPLACE "<${header}.h>" "<${lower}.h>" patched "${patched}")
    endforeach()
    if(NOT patched STREQUAL original)
        file(WRITE "${path}" "${patched}")
    endif()
endforeach()
