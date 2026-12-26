cmake_minimum_required(VERSION 3.21)

project(OutlawForgeNative VERSION 0.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 6.6 REQUIRED COMPONENTS Quick Quick3D QuickControls2 CorePrivate Network Concurrent)

# The native mesh Boolean phase uses a pinned, offline-at-runtime solid kernel.
# FetchContent verifies the archive so clean builds cannot silently drift.
include(FetchContent)
set(_OUTLAW_PREVIOUS_BUILD_SHARED_LIBS "${BUILD_SHARED_LIBS}")
set(BUILD_SHARED_LIBS OFF)
set(MANIFOLD_TEST OFF)
set(MANIFOLD_CBIND OFF)
set(MANIFOLD_DOWNLOADS OFF)
set(MANIFOLD_PAR OFF)
set(MANIFOLD_NO_IOSTREAM ON)
set(MANIFOLD_CROSS_SECTION OFF)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
FetchContent_Declare(manifold
    URL https://github.com/elalish/manifold/archive/refs/tags/v3.5.1.tar.gz
    URL_HASH SHA256=1B42F28D7C1C6D07DF7244CA22CB7D82DE980899001969C9985C2662A77EB43C
)
FetchContent_MakeAvailable(manifold)
set_property(TARGET manifold PROPERTY AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
set(BUILD_SHARED_LIBS "${_OUTLAW_PREVIOUS_BUILD_SHARED_LIBS}")
unset(_OUTLAW_PREVIOUS_BUILD_SHARED_LIBS)
unset(MANIFOLD_TEST)
unset(MANIFOLD_CBIND)
unset(MANIFOLD_DOWNLOADS)
unset(MANIFOLD_PAR)
unset(MANIFOLD_NO_IOSTREAM)
unset(MANIFOLD_CROSS_SECTION)

qt_standard_project_setup(REQUIRES 6.6)

qt_add_executable(outlaw-forge-native
    src/main.cpp
    src/NativeUpdater.h
    src/NativeUpdater.cpp
    src/NativeMeshOperations.h
    src/NativeMeshOperations.cpp
    src/NativeProjectStore.h
    src/NativeProjectStore.cpp
    resources/icons.qrc
    src/MeshGeometry.h
    src/MeshGeometry.cpp
    src/third_party/mapbox/earcut.hpp
)

if(WIN32)
    target_sources(outlaw-forge-native PRIVATE resources/outlaw-forge.rc)
endif()

# MinGW's moc predefines probe fails when CMake is installed under a path with
# spaces. The project headers do not rely on compiler-only preprocessor state.
set_property(TARGET outlaw-forge-native PROPERTY AUTOMOC_COMPILER_PREDEFINES OFF)

set_source_files_properties(qml/BooleanScenePlan.js PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE)
qt_add_qml_module(outlaw-forge-native
    URI OutlawForge.Native
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/BooleanScenePlan.js
)

target_link_libraries(outlaw-forge-native PRIVATE
    Qt6::Network
    Qt6::Concurrent
    Qt6::Quick
    Qt6::Quick3D
    Qt6::QuickControls2
    Qt6::CorePrivate
    manifold
)
target_compile_definitions(outlaw-forge-native PRIVATE OUTLAW_NATIVE_VERSION="${PROJECT_VERSION}")

target_include_directories(outlaw-forge-native PRIVATE src/third_party)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 6.6 REQUIRED COMPONENTS Test)
    qt_add_executable(native-updater-tests
        tests/NativeUpdaterTests.cpp
        src/NativeUpdater.h
        src/NativeUpdater.cpp
    )
    set_property(TARGET native-updater-tests PROPERTY AUTOMOC_COMPILER_PREDEFINES OFF)
    target_link_libraries(native-updater-tests PRIVATE
        Qt6::Network
        Qt6::Test
    )
    add_test(NAME native-updater-tests
        COMMAND ${CMAKE_COMMAND} -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Test>;$ENV{PATH}"
            $<TARGET_FILE:native-updater-tests>
    )
    set_tests_properties(native-updater-tests PROPERTIES TIMEOUT 30)

    qt_add_executable(native-mesh-slice-tests
        tests/MeshGeometrySliceTests.cpp
        src/MeshGeometry.h
        src/MeshGeometry.cpp
        src/third_party/mapbox/earcut.hpp
    )
    set_property(TARGET native-mesh-slice-tests PROPERTY AUTOMOC_COMPILER_PREDEFINES OFF)
    target_include_directories(native-mesh-slice-tests PRIVATE src/third_party)
    target_link_libraries(native-mesh-slice-tests PRIVATE
        Qt6::Quick
        Qt6::Quick3D
        Qt6::CorePrivate
        Qt6::Test
        manifold
    )
    add_test(NAME native-mesh-slice-tests
        COMMAND ${CMAKE_COMMAND} -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Test>;$ENV{PATH}"
            $<TARGET_FILE:native-mesh-slice-tests>
    )
    set_tests_properties(native-mesh-slice-tests PROPERTIES TIMEOUT 30)

    qt_add_executable(native-project-store-tests
        tests/NativeProjectStoreTests.cpp
        src/NativeMeshOperations.cpp
        src/NativeUpdater.cpp
        src/NativeProjectStore.h
        src/NativeProjectStore.cpp
        src/MeshGeometry.h
        src/MeshGeometry.cpp
        src/third_party/mapbox/earcut.hpp
    )
    set_property(TARGET native-project-store-tests PROPERTY AUTOMOC_COMPILER_PREDEFINES OFF)
    target_include_directories(native-project-store-tests PRIVATE src src/third_party)
    target_link_libraries(native-project-store-tests PRIVATE
        Qt6::Concurrent
        Qt6::Network
        Qt6::QuickControls2
        Qt6::Quick
        Qt6::Quick3D
        Qt6::CorePrivate
        Qt6::Test
        manifold
    )
    add_test(NAME native-project-store-tests
        COMMAND ${CMAKE_COMMAND} -E env
            "QT_QPA_PLATFORM=offscreen" "QT_QUICK_BACKEND=software"
            "QT_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::Test>/../plugins"
            "PATH=$<TARGET_FILE_DIR:Qt6::Test>;$ENV{PATH}"
            $<TARGET_FILE:native-project-store-tests>
    )
    set_tests_properties(native-project-store-tests PROPERTIES TIMEOUT 120)

    qt_add_executable(native-slice-plane-tests
        tests/SlicePlaneMapperTests.cpp
        src/SlicePlaneMapper.h
        src/SlicePlaneMapper.cpp
    )
    set_property(TARGET native-slice-plane-tests PROPERTY AUTOMOC_COMPILER_PREDEFINES OFF)
    target_link_libraries(native-slice-plane-tests PRIVATE
        Qt6::Quick
        Qt6::Test
    )
    add_test(NAME native-slice-plane-tests
        COMMAND ${CMAKE_COMMAND} -E env
            "PATH=$<TARGET_FILE_DIR:Qt6::Test>;$ENV{PATH}"
            $<TARGET_FILE:native-slice-plane-tests>
    )
    set_tests_properties(native-slice-plane-tests PROPERTIES TIMEOUT 30)

endif()

if(WIN32)
    find_program(QT_WINDEPLOYQT_EXECUTABLE
        NAMES windeployqt windeployqt6
        HINTS "${Qt6_DIR}/../../../bin"
    )
    if(QT_WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET outlaw-forge-native POST_BUILD
            COMMAND "${QT_WINDEPLOYQT_EXECUTABLE}"
                --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/qml"
                --compiler-runtime
                --no-translations
                --verbose 0
                "$<TARGET_FILE:outlaw-forge-native>"
            COMMENT "Deploying Qt runtime and QML dependencies beside outlaw-forge-native"
            VERBATIM
        )
    else()
        message(WARNING "windeployqt was not found. The executable will require Qt runtime DLLs on PATH.")
    endif()
endif()
