cmake_minimum_required(VERSION 3.21)

project(KolkataEscape LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT MSVC)
    add_compile_options(-O2)
endif()

# Find Qt 6 (compatible with Qt 6.5 LTS up through Qt 6.12+)
find_package(Qt6 REQUIRED COMPONENTS Widgets Quick Quick3D)

qt_standard_project_setup(REQUIRES 6.5)

# Stage 3: 3D Map Viewer (Qt Quick 3D)
qt_add_executable(KolkataEscape
    src/main.cpp
    src/MapData.h
    src/MapData.cpp
    src/MapLoader.h
    src/MapLoader.cpp
    src/TextureGenerator.h
    src/TextureGenerator.cpp
    src/FacadeAtlas.h
    src/FacadeAtlas.cpp
    src/GeometryBuilders.h
    src/GeometryBuilders.cpp
    src/TileBuilder.h
    src/TileBuilder.cpp
    src/LandmarkBuilder.h
    src/LandmarkBuilder.cpp
    src/CampusBuilder.h
    src/CampusBuilder.cpp
    src/StreetFurniture.h
    src/StreetFurniture.cpp
    src/TrafficSystem.h
    src/TrafficSystem.cpp
    src/CarModelGeometry.h
    src/CarModelGeometry.cpp
    src/GateController.h
    src/GateController.cpp
    src/CollisionDebugGeometry.h
    src/CollisionDebugGeometry.cpp
    src/VehicleController.h
    src/VehicleController.cpp
    src/KolkataMinimap.h
    src/KolkataMinimap.cpp
)

set_source_files_properties(qml/Scene.qml PROPERTIES
    QT_RESOURCE_ALIAS Scene.qml
)
set_source_files_properties(qml/CarVisualModel.qml PROPERTIES
    QT_RESOURCE_ALIAS CarVisualModel.qml
)
set_source_files_properties(qml/CockpitVisualModel.qml PROPERTIES
    QT_RESOURCE_ALIAS CockpitVisualModel.qml
)
set_source_files_properties(qml/ground.frag PROPERTIES
    QT_RESOURCE_ALIAS ground.frag
)
set_source_files_properties(qml/facade.frag PROPERTIES
    QT_RESOURCE_ALIAS facade.frag
)
set_source_files_properties(qml/shopfront.frag PROPERTIES
    QT_RESOURCE_ALIAS shopfront.frag
)

qt_add_qml_module(KolkataEscape
    URI KolkataEscape
    VERSION 1.0
    QML_FILES
        qml/Scene.qml
        qml/CarVisualModel.qml
        qml/CockpitVisualModel.qml
    RESOURCES
        qml/ground.frag
        qml/facade.frag
        qml/shopfront.frag
)

target_include_directories(KolkataEscape PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party
)

target_compile_definitions(KolkataEscape PRIVATE
    KOLKATA_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
    KOLKATA_CACHE_DIR="${CMAKE_SOURCE_DIR}/cache"
)

target_link_libraries(KolkataEscape PRIVATE
    Qt6::Quick
    Qt6::Quick3D
    Qt6::Widgets
)

# Stage 1: 2D Map Viewer (separate target)
qt_add_executable(KolkataEscape2D
    src/main2d.cpp
    src/MapData.h
    src/MapData.cpp
    src/MapView.h
    src/MapView.cpp
)

target_compile_definitions(KolkataEscape2D PRIVATE
    KOLKATA_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
)

target_link_libraries(KolkataEscape2D PRIVATE
    Qt6::Widgets
)
