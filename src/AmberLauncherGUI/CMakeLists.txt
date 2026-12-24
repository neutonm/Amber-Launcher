
# Package the launcher's own install rules alongside its game data.
set(saved_install_component "${CMAKE_INSTALL_DEFAULT_COMPONENT_NAME}")
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME NAppGUIDesktop)
nap_desktop_app(AmberLauncherGUI "AmberLauncher" NRC_EMBEDDED)
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME "${saved_install_component}")
unset(saved_install_component)
target_sources(AmberLauncherGUI PRIVATE
    UpdateFiles.c
    LauncherLog.c
    LauncherLog.unix.c
    LauncherLog.win.c
)
target_include_directories(AmberLauncherGUI PRIVATE
    ${PROJECT_SOURCE_DIR}/include
)
Message("SOURCE DIR: ${CMAKE_SOURCE_DIR}")
add_custom_command(TARGET AmberLauncherGUI
                   POST_BUILD
                   COMMAND ${CMAKE_COMMAND} -E copy
                           $<TARGET_FILE:AmberLauncherGUI>
                           ${CMAKE_SOURCE_DIR})

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_include_directories(AmberLauncherGUI SYSTEM PRIVATE ${GTK3_INCLUDE_DIRS})
    add_custom_command(TARGET AmberLauncherGUI POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${PROJECT_SOURCE_DIR}/icon.ico"
                "$<TARGET_FILE:AmberLauncherGUI>.ico"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${PROJECT_SOURCE_DIR}/icon.ico"
                "${PROJECT_SOURCE_DIR}/$<TARGET_FILE_NAME:AmberLauncherGUI>.ico"
        VERBATIM
    )
endif()

if(WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    install(FILES "${PROJECT_SOURCE_DIR}/icon.ico"
        DESTINATION . RENAME "${PROJECT_EXE_NAME}.ico")
endif()
