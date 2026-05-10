cmake_minimum_required(VERSION 4.2)
project(MemoryAllocationProject)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

set(CMAKE_AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/forms")

find_package(Qt6 COMPONENTS
        Core
        Gui
        Widgets
        REQUIRED)

add_executable(MemoryAllocationProject sources/main.cpp
        sources/mainwindow.cpp
        headers/mainwindow.h
        forms/mainwindow.ui)

target_link_libraries(MemoryAllocationProject
        Qt::Core
        Qt::Gui
        Qt::Widgets
)

