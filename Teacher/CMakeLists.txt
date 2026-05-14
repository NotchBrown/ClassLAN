cmake_minimum_required(VERSION 3.21)

project(ClassLANTeacher VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

option(ENABLE_DEBUG_LOG "Enable debug logging to file" OFF)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Sql Network)

qt_standard_project_setup()

set(TEACHER_SOURCES
    src/main.cpp
    inc/main.h
    src/server/class_server.cpp
    inc/server/class_server.h
    inc/service/student_mgmt_service.h
    src/service/student_mgmt_service.cpp
    inc/widget/main_window/main_window.h
    src/widget/main_window/main_window.cpp
    src/widget/main_window/main_window.ui
    inc/widget/class_mgr/class_mgr.h
    src/widget/class_mgr/class_mgr.cpp
    src/widget/class_mgr/class_mgr.ui
    inc/widget/class_mgr/add_class_dialog.h
    src/widget/class_mgr/add_class_dialog.cpp
    src/widget/class_mgr/add_class_dialog.ui
    inc/widget/class_mgr/add_group_dialog.h
    src/widget/class_mgr/add_group_dialog.cpp
    src/widget/class_mgr/add_group_dialog.ui
    inc/widget/class_mgr/add_student_dialog.h
    src/widget/class_mgr/add_student_dialog.cpp
    src/widget/class_mgr/add_student_dialog.ui
    inc/widget/path_editor/class_path_editor.h
    src/widget/path_editor/class_path_editor.cpp
    src/widget/path_editor/class_path_editor.ui
    inc/widget/settings/remote_settings_dialog.h
    src/widget/settings/remote_settings_dialog.cpp
    src/widget/settings/remote_settings_dialog.ui
    inc/widget/settings/start_class_dialog.h
    src/widget/settings/start_class_dialog.cpp
    src/widget/settings/start_class_dialog.ui
    inc/widget/settings/class_settings_dialog.h
    src/widget/settings/class_settings_dialog.cpp
    src/widget/settings/class_settings_dialog.ui
    inc/widget/settings/vnc_settings_dialog.h
    src/widget/settings/vnc_settings_dialog.cpp
    src/widget/settings/vnc_settings_dialog.ui
    inc/widget/settings/certificate_manager.h
    src/widget/settings/certificate_manager.cpp
    src/widget/settings/certificate_manager.ui
    inc/widget/student_card/student_card.h
    src/widget/student_card/student_card.cpp
    src/widget/student_card/student_card.ui
    inc/widget/student_viewer/student_viewer.h
    src/widget/student_viewer/student_viewer.cpp
    src/widget/student_viewer/student_viewer.ui
    inc/widget/student_viewer/student_screen_widget.h
    src/widget/student_viewer/student_screen_widget.cpp
    src/widget/chat/teacher_chat_widget.ui
    inc/widget/chat/teacher_chat_widget.h
    src/widget/chat/teacher_chat_widget.cpp
    inc/widget/about/about_widget.h
    src/widget/about/about_widget.cpp
    src/widget/about/about_widget.ui
    src/widget/update/update_widget.cpp
    inc/widget/update/update_widget.h
    src/widget/update/update_widget.ui
    src/vnc/vnc_server_manager.cpp
    inc/vnc/vnc_server_manager.h
    src/vnc/broadcast_controller.cpp
    inc/vnc/broadcast_controller.h
    src/resource/teacher.qrc
)

qt_add_executable(ClassLANTeacher WIN32 ${TEACHER_SOURCES})

set_target_properties(ClassLANTeacher PROPERTIES
    WIN32_EXECUTABLE TRUE
    ICON "src/resource/icon/app.ico"
)

target_sources(ClassLANTeacher PRIVATE
    src/crypto/openssl_cert.cpp
)

# OpenSSL support: prefer project-local prebuilt tree under Lib/openssl-prebuilt
if(NOT DEFINED OPENSSL_ROOT_DIR)
    if(EXISTS "${CMAKE_SOURCE_DIR}/Lib/openssl-prebuilt")
        message(STATUS "Using prebuilt OpenSSL at ${CMAKE_SOURCE_DIR}/Lib/openssl-prebuilt")
        set(OPENSSL_ROOT_DIR "${CMAKE_SOURCE_DIR}/Lib/openssl-prebuilt" CACHE PATH "OpenSSL root" FORCE)
    endif()
endif()

find_package(OpenSSL REQUIRED)

# libvncserver support - use prebuilt library
set(LIBVNCSERVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Lib/libvncserver-prebuilt/mingw-w64-x86_64-libvncserver-0.9.15-3-any/mingw64")
set(LIBVNCSERVER_INCLUDE_DIR "${LIBVNCSERVER_DIR}/include")
set(LIBVNCSERVER_LIB_DIR "${LIBVNCSERVER_DIR}/lib")

# Add libvncserver include directory
include_directories(${LIBVNCSERVER_INCLUDE_DIR})

# Link against prebuilt libraries
link_directories(${LIBVNCSERVER_LIB_DIR})

target_include_directories(ClassLANTeacher PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/server
    ${CMAKE_CURRENT_SOURCE_DIR}/src/service
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/service
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/main_window
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/main_window
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/class_mgr
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/class_mgr
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/path_editor
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/path_editor
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/settings
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/settings
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/student_card
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/student_card
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/student_viewer
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/student_viewer
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/chat
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/chat
    ${CMAKE_CURRENT_SOURCE_DIR}/src/widget/about
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/about
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/widget/update
    ${CMAKE_CURRENT_SOURCE_DIR}/src/vnc
    ${CMAKE_CURRENT_SOURCE_DIR}/inc/vnc
)

target_link_libraries(ClassLANTeacher PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Sql
    Qt6::Network
    OpenSSL::Crypto
    OpenSSL::SSL
    "${LIBVNCSERVER_LIB_DIR}/libvncserver.dll.a"
    "${LIBVNCSERVER_LIB_DIR}/libvncclient.dll.a"
)

if(ENABLE_DEBUG_LOG)
    target_compile_definitions(ClassLANTeacher PRIVATE ENABLE_DEBUG_LOG)
endif()

install(TARGETS ClassLANTeacher RUNTIME DESTINATION .)
