cmake_minimum_required(VERSION 3.21)

project(ClassLANStudent VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Network)

qt_standard_project_setup()

set(STUDENT_SOURCES
    src/main.cpp
    inc/main.h
    src/widget/main_window/main_window.cpp
    inc/widget/main_window/main_window.h
    src/widget/main_window/main_window.ui
)

qt_add_executable(ClassLANStudent WIN32 ${STUDENT_SOURCES})

target_include_directories(ClassLANStudent PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/main_window
)

target_link_libraries(ClassLANStudent PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Network
)

install(TARGETS ClassLANStudent RUNTIME DESTINATION .)
