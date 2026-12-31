cmake_minimum_required(VERSION 3.19)
project(Galvo_PC LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTORCC ON)
add_compile_options("$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

find_package(Qt6 6.6.3 EXACT REQUIRED COMPONENTS Core SerialPort Widgets)
set(QT_VERSION_MAJOR 6)

qt_standard_project_setup()
add_subdirectory(third_party/ElaWidgetTools)

qt_add_executable(Galvo_PC
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    control/modeprotocol.cpp
    ui/tracking/trackingpage.cpp
    control/galvocontroller.cpp
    control/galvocontroller.h
    control/cubetrajectory.cpp
    control/cubetrajectory.h
    control/galvoprotocol.cpp
    control/galvoprotocol.h
    control/handdrawtrajectory.cpp
    control/handdrawtrajectory.h
    control/texttrajectory.cpp
    control/texttrajectory.h
    control/scanorientation.cpp
    control/scanorientation.h
    resources/galvo-app.qrc
    ui/drawing/drawingpage.cpp
    ui/drawing/drawingpage.h
    ui/drawing/drawingcontrols.cpp
    ui/drawing/drawingcontrols.h
    ui/drawing/trajectorypreview.cpp
    ui/drawing/trajectorypreview.h
    ui/drawing/scanorientationtoolbar.cpp
    ui/drawing/scanorientationtoolbar.h
    ui/shell/titlebarmenus.cpp
    ui/shell/titlebarmenus.h
)

if(WIN32)
    enable_language(RC)
    set(galvo_icon_rc "${CMAKE_CURRENT_BINARY_DIR}/galvo-app.rc")
    configure_file(resources/galvo-app.rc.in "${galvo_icon_rc}" @ONLY)
    set_source_files_properties("${galvo_icon_rc}" PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/galvo-idea.ico"
    )
    target_sources(Galvo_PC PRIVATE "${galvo_icon_rc}")
endif()

target_include_directories(Galvo_PC PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

target_link_libraries(Galvo_PC
    PRIVATE
        Qt::Core
        Qt::SerialPort
        Qt::Widgets
        Ela::WidgetTools
)

add_custom_command(TARGET Galvo_PC POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:ElaWidgetTools> $<TARGET_FILE_DIR:Galvo_PC>
)

install(TARGETS Galvo_PC
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET Galvo_PC
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
