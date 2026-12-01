cmake_minimum_required(VERSION 3.21)

project(KolkataEscape LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/bigobj)
elseif(MINGW)
    add_compile_options(-Wa,-mbig-obj)
endif()

# Find Qt 6 (compatible with Qt 6.5 LTS up through Qt 6.12+)
find_package(Qt6 REQUIRED COMPONENTS Widgets Quick Quick3D Multimedia)

option(ENABLE_RACE_MODE "Enable local split-screen racing mode" ON)

qt_standard_project_setup(REQUIRES 6.5)

# Stage 3: 3D Map Viewer (Qt Quick 3D)
qt_add_executable(KolkataEscape
    src/main.cpp
    src/MapData.h
    src/MapData.cpp
    src/ElevationSystem.h
    src/ElevationSystem.cpp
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
    src/LandmarkAudit.h
    src/LandmarkAudit.cpp
    src/CampusBuilder.h
    src/CampusBuilder.cpp
    src/MissionSystem.h
    src/MissionSystem.cpp
    src/CheckpointSystem.h
    src/CheckpointSystem.cpp
    src/DialogueSystem.h
    src/DialogueSystem.cpp
    src/CutsceneSystem.h
    src/CutsceneSystem.cpp
    src/EventScheduler.h
    src/EventScheduler.cpp
    src/Minimap.h
    src/Minimap.cpp
    src/StreetFurniture.h
    src/StreetFurniture.cpp
    src/TrafficSystem.h
    src/TrafficSystem.cpp
    src/CrashFXSystem.h
    src/CrashFXSystem.cpp
    src/GameManager.h
    src/GameManager.cpp
    src/CinematicPlayer.h
    src/CinematicPlayer.cpp
    src/StorySlidePlayer.h
    src/StorySlidePlayer.cpp
    src/IncidentPlayer.h
    src/IncidentPlayer.cpp
    src/InputRouter.h
    src/InputRouter.cpp
    src/MarkerVisibility.h
    src/MarkerVisibility.cpp
    src/VfxSystem.h
    src/VfxSystem.cpp
    src/AlienFleet.h
    src/AlienFleet.cpp
    src/RailwaySystem.h
    src/RailwaySystem.cpp
    src/InvasionDirector.h
    src/InvasionDirector.cpp
    src/DamageStateSystem.h
    src/DamageStateSystem.cpp
    src/Act0System.h
    src/Act0System.cpp
    src/CarModelGeometry.h
    src/CarModelGeometry.cpp
    src/GateController.h
    src/GateController.cpp
    src/CollisionDebugGeometry.h
    src/CollisionDebugGeometry.cpp
    src/VehicleController.h
    src/VehicleController.cpp
    src/NavigationSystem.h
    src/NavigationSystem.cpp
    src/PlayerCharacter.h
    src/PlayerCharacter.cpp
    src/NpcSystem.h
    src/NpcSystem.cpp
    src/NpcTaskSystem.h
    src/NpcTaskSystem.cpp
    src/RoadObstacleSystem.h
    src/RoadObstacleSystem.cpp
    src/AudioManager.h
    src/AudioManager.cpp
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
set_source_files_properties(qml/Minimap.qml PROPERTIES
    QT_RESOURCE_ALIAS Minimap.qml
)
set_source_files_properties(qml/MenuScreens.qml PROPERTIES
    QT_RESOURCE_ALIAS MenuScreens.qml
)
set_source_files_properties(qml/HumanoidModel.qml PROPERTIES
    QT_RESOURCE_ALIAS HumanoidModel.qml
)
set_source_files_properties(qml/OnFootNpcOverlay.qml PROPERTIES
    QT_RESOURCE_ALIAS OnFootNpcOverlay.qml
)
set_source_files_properties(qml/FinaleFightSequence.qml PROPERTIES
    QT_RESOURCE_ALIAS FinaleFightSequence.qml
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
set_source_files_properties(qml/pickup_zone.frag PROPERTIES
    QT_RESOURCE_ALIAS pickup_zone.frag
)
set_source_files_properties(qml/vfx_soft_particle.frag PROPERTIES
    QT_RESOURCE_ALIAS vfx_soft_particle.frag
)
set_source_files_properties(qml/vfx_veil.frag PROPERTIES
    QT_RESOURCE_ALIAS vfx_veil.frag
)
set_source_files_properties(assets/story_final/finale_arena_backdrop.png PROPERTIES
    QT_RESOURCE_ALIAS assets/story_final/finale_arena_backdrop.png
)

qt_add_qml_module(KolkataEscape
    URI KolkataEscape
    VERSION 1.0
    QML_FILES
        qml/Scene.qml
        qml/CarVisualModel.qml
        qml/CockpitVisualModel.qml
        qml/Minimap.qml
        qml/MenuScreens.qml
        qml/HumanoidModel.qml
        qml/OnFootNpcOverlay.qml
        qml/AnchorSpire.qml
        qml/FinaleFightSequence.qml
    RESOURCES
        assets/story_final/finale_arena_backdrop.png
        qml/ground.frag
        qml/facade.frag
        qml/shopfront.frag
        qml/pickup_zone.frag
        qml/vfx_soft_particle.frag
        qml/vfx_veil.frag
)

target_include_directories(KolkataEscape PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/third_party
)

target_compile_definitions(KolkataEscape PRIVATE
    KOLKATA_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
    KOLKATA_CACHE_DIR="${CMAKE_SOURCE_DIR}/cache"
    KOLKATA_ASSETS_DIR="${CMAKE_SOURCE_DIR}/assets"
)

target_link_libraries(KolkataEscape PRIVATE
    Qt6::Quick
    Qt6::Quick3D
    Qt6::Widgets
    Qt6::Multimedia
)

set_target_properties(KolkataEscape PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# This is a Qt GUI game. Use the Windows GUI subsystem so a console window
# does not cover the menu when the executable is launched outside Qt Creator.
if(WIN32)
    set_target_properties(KolkataEscape PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

add_custom_command(TARGET KolkataEscape POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:KolkataEscape>/assets
    COMMENT "Deploying assets next to executable"
)

if(ENABLE_RACE_MODE)
    target_sources(KolkataEscape PRIVATE
        src/racemode/RaceConfig.h
        src/racemode/RaceConfig.cpp
        src/racemode/RaceVehicle.h
        src/racemode/RaceVehicle.cpp
        src/racemode/RaceInputManager.h
        src/racemode/RaceInputManager.cpp
        src/racemode/RaceSurfaceLookup.h
        src/racemode/RaceSurfaceLookup.cpp
        src/racemode/RaceBakeFormat.h
        src/racemode/RaceTrackProvider.h
        src/racemode/RaceTrackProvider.cpp
        src/racemode/RaceEnvironmentProps.h
        src/racemode/RaceEnvironmentProps.cpp
        src/racemode/RaceCoinManager.h
        src/racemode/RaceCoinManager.cpp
        src/racemode/RaceTileStreamer.h
        src/racemode/RaceTileStreamer.cpp
        src/racemode/RaceCollisionSystem.h
        src/racemode/RaceCollisionSystem.cpp
        src/racemode/RacePhysics.h
        src/racemode/RacePhysics.cpp
        src/racemode/RaceRouteManager.h
        src/racemode/RaceRouteManager.cpp
        src/racemode/RaceFxManager.h
        src/racemode/RaceFxManager.cpp
        src/racemode/RaceAudioManager.h
        src/racemode/RaceAudioManager.cpp
        src/racemode/RaceManager.h
        src/racemode/RaceManager.cpp
    )
    target_include_directories(KolkataEscape PRIVATE ${CMAKE_SOURCE_DIR}/src/racemode)
    target_compile_definitions(KolkataEscape PRIVATE ENABLE_RACE_MODE=1)
    if(Qt6Multimedia_FOUND)
        target_link_libraries(KolkataEscape PRIVATE Qt6::Multimedia)
        target_compile_definitions(KolkataEscape PRIVATE ENABLE_RACE_AUDIO=1)
    endif()

    set_source_files_properties(shaders/racemode/race_ground.frag PROPERTIES
        QT_RESOURCE_ALIAS race_ground.frag
    )

    qt_add_qml_module(KolkataRace
        STATIC
        URI KolkataRace
        VERSION 1.0
        QML_FILES
            qml/racemode/RaceModeOverlay.qml
            qml/racemode/RaceSetup.qml
            qml/racemode/SplitScreenView.qml
            qml/racemode/PlayerViewport.qml
            qml/racemode/RaceHUD.qml
            qml/racemode/RaceMinimap.qml
            qml/racemode/RaceResults.qml
            qml/racemode/RaceCarModel.qml
        RESOURCES
            shaders/racemode/race_ground.frag
    )
    target_link_libraries(KolkataRace PRIVATE Qt6::Quick Qt6::Quick3D)
    target_link_libraries(KolkataEscape PRIVATE KolkataRace KolkataRaceplugin)

    add_executable(RaceMapBake
        tools/racemap_bake/main.cpp
        src/MapData.h
        src/MapData.cpp
        src/ElevationSystem.h
        src/ElevationSystem.cpp
    )
    target_include_directories(RaceMapBake PRIVATE ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/racemode ${CMAKE_SOURCE_DIR}/third_party)
    target_compile_definitions(RaceMapBake PRIVATE KOLKATA_DATA_DIR="${CMAKE_SOURCE_DIR}/data" KOLKATA_CACHE_DIR="${CMAKE_SOURCE_DIR}/cache")
    target_link_libraries(RaceMapBake PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Quick Qt6::Quick3D)
endif()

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
