cmake_minimum_required(VERSION 3.16)
project(QRCodeGUI_Qt VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Needed so moc-generated code (#include "main.moc") works with AUTOMOC
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Gui Core)
# Optional: Qt6Svg enables logo support for .svg files
find_package(Qt6 OPTIONAL_COMPONENTS Svg)

add_executable(qr_gui_qt
    main.cpp
    QrCode.cpp
)

target_link_libraries(qr_gui_qt PRIVATE Qt6::Widgets Qt6::Gui Qt6::Core)

if(Qt6Svg_FOUND)
    target_link_libraries(qr_gui_qt PRIVATE Qt6::Svg)
    target_compile_definitions(qr_gui_qt PRIVATE HAVE_QT_SVG=1)
endif()
