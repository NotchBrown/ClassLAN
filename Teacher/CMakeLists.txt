cmake_minimum_required(VERSION 3.21)

project(ClassLANTeacher VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Sql)

qt_standard_project_setup()

set(TEACHER_SOURCES
    src/main.cpp
    inc/main.h
    src/service/student_mgmt_service.cpp
    inc/service/student_mgmt_service.h
    src/widget/main_window/main_window.cpp
    inc/widget/main_window/main_window.h
    src/widget/main_window/main_window.ui
    src/widget/class_mgr/class_mgr.cpp
    inc/widget/class_mgr/class_mgr.h
    src/widget/class_mgr/class_mgr.ui
    src/widget/class_mgr/add_group_dialog.cpp
    inc/widget/class_mgr/add_group_dialog.h
    src/widget/class_mgr/add_group_dialog.ui
    src/widget/class_mgr/add_class_dialog.cpp
    inc/widget/class_mgr/add_class_dialog.h
    src/widget/class_mgr/add_class_dialog.ui
    src/widget/class_mgr/add_student_dialog.cpp
    inc/widget/class_mgr/add_student_dialog.h
    src/widget/class_mgr/add_student_dialog.ui
    src/widget/path_editor/class_path_editor.cpp
    inc/widget/path_editor/class_path_editor.h
    src/widget/path_editor/class_path_editor.ui
    src/widget/settings/remote_settings_dialog.cpp
    inc/widget/settings/remote_settings_dialog.h
    src/widget/settings/remote_settings_dialog.ui
)

qt_add_executable(ClassLANTeacher WIN32 ${TEACHER_SOURCES})

target_include_directories(ClassLANTeacher PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/service
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/main_window
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/class_mgr
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/path_editor
)

target_link_libraries(ClassLANTeacher PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Sql
)

install(TARGETS ClassLANTeacher RUNTIME DESTINATION .)
