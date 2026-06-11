cmake_minimum_required(VERSION 3.19)
project(checkers_v2 LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Concurrent Svg Network)

qt_standard_project_setup()

set(CMAKE_AUTORCC ON)

set(CMAKE_AUTOUIC_SEARCH_PATHS ${CMAKE_CURRENT_SOURCE_DIR}/forms)

qt_add_executable(checkers_v2
    WIN32 MACOSX_BUNDLE
    src/main.cpp
    src/struct.hpp
    src/checkerswidget.cpp src/checkerswidget.h
    src/bwidget.cpp src/bwidget.h
    src/twidget.cpp src/twidget.h
    src/board.cpp src/board.h
    src/piece.cpp src/piece.h
    src/movevalidator.cpp src/movevalidator.h
    src/qflowlayout.cpp src/qflowlayout.h
    src/ai_player.cpp src/ai_player.h
    src/searchwidget.cpp src/searchwidget.h
    src/dispatcher.cpp src/dispatcher.h
    src/tcpworker.cpp src/tcpworker.hpp
    forms/searchwidget.ui
    forms/checkerswidget.ui

    Images.qrc
)

target_include_directories(checkers_v2 PRIVATE src)

target_link_libraries(checkers_v2
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::Concurrent
        Qt::Svg
        Qt::Network
)

install(TARGETS checkers_v2
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET checkers_v2
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
