cmake_minimum_required(VERSION 3.21)
project(hid_radio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_AUTOMOC ON)

# Required libGLX (libopengl-dev)
find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Widgets Multimedia)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBUSB REQUIRED IMPORTED_TARGET libusb-1.0)

# Glob all source files
file(GLOB_RECURSE SOURCES
    "src/*.cpp"
    "include/*.h"
)

# Glob all QML files
file(GLOB_RECURSE QML_FILES
    "qml/*.qml"
)

# Glob all resource files
file(GLOB_RECURSE RESOURCES
    "qml/skins/icons/*.png"
)

# Set Qt policies to suppress warnings
qt6_policy(SET QTP0001 NEW)
qt6_policy(SET QTP0004 NEW)

add_executable(hid_radio main.cpp)

target_include_directories(${PROJECT_NAME}
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)

# Convert absolute paths to relative paths for QML files
set(RELATIVE_QML_FILES "")
foreach(qml_file ${QML_FILES})
    file(RELATIVE_PATH rel_path ${CMAKE_CURRENT_SOURCE_DIR} ${qml_file})
    list(APPEND RELATIVE_QML_FILES ${rel_path})
endforeach()

# Convert absolute paths to relative paths for resources
set(RELATIVE_RESOURCES "")
foreach(resource_file ${RESOURCES})
    file(RELATIVE_PATH rel_path ${CMAKE_CURRENT_SOURCE_DIR} ${resource_file})
    list(APPEND RELATIVE_RESOURCES ${rel_path})
endforeach()

qt_add_qml_module(
    hid_radio
    URI Radio
    VERSION 1.0
    SOURCES ${SOURCES}
    QML_FILES ${RELATIVE_QML_FILES}
    RESOURCES ${RELATIVE_RESOURCES}
)

target_link_libraries(hid_radio PRIVATE Qt6::Quick Qt6::Widgets Qt6::Multimedia PkgConfig::LIBUSB)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/include/Usb
        ${CMAKE_CURRENT_SOURCE_DIR}/include/Tray
        ${CMAKE_CURRENT_SOURCE_DIR}/include/Settings
)

