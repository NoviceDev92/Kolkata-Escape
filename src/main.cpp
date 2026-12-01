#include "Act0System.h"
#include "AlienFleet.h"
#include "AudioManager.h"
#include "CampusBuilder.h"
#include "CarModelGeometry.h"
#include "CheckpointSystem.h"
#include "CinematicPlayer.h"
#include "CollisionDebugGeometry.h"
#include "CrashFXSystem.h"
#include "CutsceneSystem.h"
#include "DamageStateSystem.h"
#include "DialogueSystem.h"
#include "EventScheduler.h"
#include "FacadeAtlas.h"
#include "GameManager.h"
#include "GateController.h"
#include "IncidentPlayer.h"
#include "InputRouter.h"
#include "InvasionDirector.h"
#include "LandmarkAudit.h"
#include "LandmarkBuilder.h"
#include "MapLoader.h"
#include "MarkerVisibility.h"
#include "Minimap.h"
#include "MissionSystem.h"
#include "NavigationSystem.h"
#include "NpcSystem.h"
#include "NpcTaskSystem.h"
#include "PlayerCharacter.h"
#include "RailwaySystem.h"
#include "RoadObstacleSystem.h"
#include "StorySlidePlayer.h"
#include "StreetFurniture.h"
#include "TextureGenerator.h"
#include "TileBuilder.h"
#include "TrafficSystem.h"
#include "VehicleController.h"
#include "VfxSystem.h"
#include <QElapsedTimer>
#include <cmath>

#ifdef ENABLE_RACE_MODE
#include "RaceManager.h"
#include <QtQml/QQmlExtensionPlugin>
Q_IMPORT_QML_PLUGIN(KolkataRacePlugin)
#endif

#include <QDebug>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuick3D>
#include <QQuickWindow>
#include <QSurfaceFormat>
#include <QTimer>
#include <QtQml>

int main(int argc, char *argv[]) {
  QGuiApplication app(argc, argv);
  app.setApplicationName("KolkataEscape");
  app.setApplicationDisplayName("Kolkata Escape - Stage 4A: Drivable Car");

  qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &context,
                            const QString &msg) {
    Q_UNUSED(type);
    Q_UNUSED(context);
    fprintf(stderr, "%s\n", msg.toLocal8Bit().constData());
    fflush(stderr);
  });

  QSurfaceFormat::setDefaultFormat(QQuick3D::idealSurfaceFormat(2));

  TextureGenerator textureGen;
  textureGen.ensureTextures();

  FacadeAtlas facadeAtlas;
  facadeAtlas.ensureAtlases();

  MapLoader loader;
  if (!loader.load()) {
    qCritical() << "Failed to load Kolkata map data. Exiting.";
    return 1;
  }

  qmlRegisterAnonymousType<TileModel>("KolkataEscape", 1);
  qmlRegisterAnonymousType<TileGeometry>("KolkataEscape", 1);
  qmlRegisterAnonymousType<TreeInstancing>("KolkataEscape", 1);
  qmlRegisterAnonymousType<PropInstancing>("KolkataEscape", 1);
  qmlRegisterAnonymousType<CarPartGeometry>("KolkataEscape", 1);
  qmlRegisterType<CollisionDebugGeometry>("KolkataEscape", 1, 0,
                                          "CollisionDebugGeometry");

  TileManager tileManager(&loader);

  LandmarkBuilder landmarkBuilder;
  landmarkBuilder.build();

  CampusBuilder campusBuilder;
  campusBuilder.build(loader);

  loader.landmarkAudit().buildVisuals(loader.mapData());

  StreetFurniture streetFurniture(&loader);
  streetFurniture.initialize();

  TrafficSystem trafficSystem(&loader);
  trafficSystem.initialize();

  MissionSystem missionSystem;
  missionSystem.initialize(loader.mapData(), loader.elevationSystem());

  Minimap minimap;
  minimap.initialize(loader.mapData(), loader.elevationSystem(),
                     &loader.landmarkAudit(), &missionSystem, &trafficSystem);

  CarModel carModel;
  CrashFXSystem crashFx;
  crashFx.initialize();
  VehicleController vehicleCtrl;
  vehicleCtrl.initialize(&loader, &streetFurniture, &trafficSystem, &crashFx);

  CheckpointSystem checkpointSystem;
  DialogueSystem dialogueSystem;
  dialogueSystem.loadJson(QStringLiteral(KOLKATA_DATA_DIR "/dialogue.json"));
  CutsceneSystem cutsceneSystem;
  cutsceneSystem.initialize(&dialogueSystem);
  cutsceneSystem.loadJson(QStringLiteral(KOLKATA_DATA_DIR "/cutscenes.json"));
  EventScheduler eventScheduler;
  eventScheduler.initialize(&dialogueSystem, &missionSystem);
  eventScheduler.loadJson(QStringLiteral(KOLKATA_DATA_DIR "/event_beats.json"));

  GameManager gameManager;
  gameManager.initialize(&vehicleCtrl, &missionSystem, &checkpointSystem,
                         &dialogueSystem, &cutsceneSystem, &eventScheduler,
                         &minimap);
  VfxSystem vfxSystem;
  vfxSystem.initialize(&vehicleCtrl, &missionSystem);
  AlienFleet alienFleet;
  alienFleet.initialize(&vfxSystem, &gameManager);
  eventScheduler.setVfxSystem(&vfxSystem);

  RailwaySystem railwaySystem(&loader);
  railwaySystem.initialize(&vehicleCtrl, &vfxSystem);
  trafficSystem.setRailwaySystem(&railwaySystem);

  InvasionDirector invasionDirector;
  invasionDirector.initialize(&gameManager, &missionSystem, &vfxSystem,
                              &alienFleet, &dialogueSystem, &cutsceneSystem,
                              &trafficSystem);
  invasionDirector.loadJson(QStringLiteral(KOLKATA_DATA_DIR "/invasion.json"));

  DamageStateSystem damageState(&loader);
  damageState.initialize(&gameManager, &missionSystem, &vfxSystem);

  Act0System act0System;
  act0System.initialize(&gameManager, &vehicleCtrl, &minimap, &missionSystem,
                        &dialogueSystem, &checkpointSystem, &vfxSystem,
                        &alienFleet, &invasionDirector);
  act0System.loadJson(QStringLiteral(KOLKATA_DATA_DIR "/act0.json"));
  gameManager.setDamageAndAct0(&damageState, &act0System);
  InputRouter inputRouter;
  inputRouter.initialize(&gameManager);

  NavigationSystem navSystem(&loader);
  navSystem.initialize(&streetFurniture, &trafficSystem);
  PlayerCharacter playerChar;
  playerChar.initialize(&vehicleCtrl, &navSystem, &inputRouter);
  NpcSystem npcSystem;
  npcSystem.initialize(&navSystem, &vehicleCtrl, &playerChar, &missionSystem,
                       &trafficSystem);
  NpcTaskSystem npcTaskSystem;
  npcTaskSystem.initialize(&navSystem, &npcSystem, &playerChar, &vehicleCtrl,
                           &missionSystem, &dialogueSystem, &vfxSystem,
                           &act0System);
  npcTaskSystem.loadJson(QStringLiteral(KOLKATA_DATA_DIR "/npc_tasks.json"));
  RoadObstacleSystem roadObstacles(&loader);
  roadObstacles.loadFromFile(
      QStringLiteral(KOLKATA_DATA_DIR "/road_obstacles.json"));
  vehicleCtrl.setRoadObstacleSystem(&roadObstacles);
  QObject::connect(&roadObstacles, &RoadObstacleSystem::blockedEdgesUpdated,
                   &missionSystem, &MissionSystem::setDynamicBlockedEdges);
  gameManager.setCharacterSystems(&playerChar, &npcSystem, &npcTaskSystem);
  gameManager.setPart2Systems(&trafficSystem, &invasionDirector, &roadObstacles,
                              &vfxSystem);
  gameManager.setM02Systems(&railwaySystem, &alienFleet);

  MarkerVisibility markerVisibility;
  markerVisibility.initialize(&gameManager, &missionSystem);
  CinematicPlayer cinematicPlayer;
  cinematicPlayer.initialize();
  cinematicPlayer.loadJson(
      QStringLiteral(KOLKATA_DATA_DIR "/intro_cinematic.json"));

  StorySlidePlayer slidePlayer;
  const QString slidesJsonPath =
      QFileInfo::exists(QStringLiteral("assets/story_intro/slides.json"))
          ? QStringLiteral("assets/story_intro/slides.json")
          : QStringLiteral(KOLKATA_DATA_DIR
                           "/../assets/story_intro/slides.json");
  const QString introV2JsonPath =
      QFileInfo::exists(QStringLiteral("assets/story_intro/slides_v2.json"))
          ? QStringLiteral("assets/story_intro/slides_v2.json")
          : QStringLiteral(KOLKATA_DATA_DIR
                           "/../assets/story_intro/slides_v2.json");
  const QString m02SlidesJsonPath =
      QFileInfo::exists(QStringLiteral("assets/story_m02/m02_slides.json"))
          ? QStringLiteral("assets/story_m02/m02_slides.json")
          : QStringLiteral(KOLKATA_DATA_DIR
                           "/../assets/story_m02/m02_slides.json");
  const QString finaleSlidesJsonPath =
      QFileInfo::exists(QStringLiteral("assets/story_final/finale_slides.json"))
          ? QStringLiteral("assets/story_final/finale_slides.json")
          : QStringLiteral(KOLKATA_DATA_DIR
                           "/../assets/story_final/finale_slides.json");
  const QString campaignSlidesJsonPath =
      QFileInfo::exists(QStringLiteral("assets/story_campaign/campaign_slides.json"))
          ? QStringLiteral("assets/story_campaign/campaign_slides.json")
          : QStringLiteral(KOLKATA_DATA_DIR
                           "/../assets/story_campaign/campaign_slides.json");
  slidePlayer.loadJson(slidesJsonPath);

  IncidentPlayer incidentPlayer;
  incidentPlayer.initialize();
  incidentPlayer.loadTimeline(
      QStringLiteral(KOLKATA_DATA_DIR "/incident_timeline.json"));

  AudioManager audioManager;
  audioManager.initialize(&gameManager, &vehicleCtrl);
  audioManager.hookCheckpointSystem(&checkpointSystem);
  audioManager.hookMissionSystem(&missionSystem);
  audioManager.hookRailwaySystem(&railwaySystem);
  audioManager.hookInvasionDirector(&invasionDirector);
  audioManager.hookStorySlidePlayer(&slidePlayer);
  audioManager.hookCinematicPlayer(&cinematicPlayer);
  audioManager.hookIncidentPlayer(&incidentPlayer);
  audioManager.hookDialogueSystem(&dialogueSystem);

  QObject::connect(&gameManager, &GameManager::storyDeckRequested, &gameManager,
                   [&](const QString &deckId) {
                     incidentPlayer.stop();
                     const bool isCampaignDeck = deckId == QLatin1String("m18_run") ||
                                                 deckId.startsWith(QLatin1String("m03_")) ||
                                                 deckId.startsWith(QLatin1String("m04_")) ||
                                                 deckId.startsWith(QLatin1String("m05_")) ||
                                                 deckId.startsWith(QLatin1String("m06_")) ||
                                                 deckId.startsWith(QLatin1String("m07_")) ||
                                                 deckId.startsWith(QLatin1String("m08_")) ||
                                                 deckId.startsWith(QLatin1String("m09_")) ||
                                                 deckId.startsWith(QLatin1String("m10_")) ||
                                                 deckId.startsWith(QLatin1String("m11_")) ||
                                                 deckId.startsWith(QLatin1String("m12_")) ||
                                                 deckId.startsWith(QLatin1String("m13_")) ||
                                                 deckId.startsWith(QLatin1String("m14_")) ||
                                                 deckId.startsWith(QLatin1String("m15_")) ||
                                                 deckId.startsWith(QLatin1String("m16_")) ||
                                                 deckId.startsWith(QLatin1String("m17_"));
                     const QString &deckPath = deckId == QLatin1String("m18_epilogue")
                                                   ? finaleSlidesJsonPath
                                                   : (isCampaignDeck ? campaignSlidesJsonPath
                                                   : (deckId.startsWith(QLatin1String("m02_"))
                                                          ? m02SlidesJsonPath
                                                          : introV2JsonPath));
                     if (!slidePlayer.loadDeck(deckPath, deckId)) {
                       qWarning() << "[Story] Unable to load canonical deck" << deckId
                                  << "from" << deckPath;
                       gameManager.onStoryDeckFinished(deckId);
                       return;
                     }
                     slidePlayer.start(gameManager.reduceMotion());
                   });
  QObject::connect(&slidePlayer, &StorySlidePlayer::slidesFinished,
                   &gameManager, [&]() {
                     gameManager.onStoryDeckFinished(slidePlayer.deckId());
                   });
  QObject::connect(&gameManager, &GameManager::phaseBSkyFractureRequested,
                   &gameManager, [&]() {
                     slidePlayer.stop();
                     incidentPlayer.stop();
                     incidentPlayer.startSequence(false,
                                                  gameManager.reduceMotion());
                   });
  QObject::connect(
      &incidentPlayer, &IncidentPlayer::modeChanged, &gameManager, [&]() {
        if (gameManager.state() == GameManager::StoryIntro &&
            (incidentPlayer.mode() == IncidentPlayer::ModePlayingBaked ||
             incidentPlayer.mode() == IncidentPlayer::ModePlayingLive)) {
          gameManager.setIntroPhase(GameManager::IntroIncident);
        }
      });
  QObject::connect(&incidentPlayer, &IncidentPlayer::incidentFinished,
                   &gameManager,
                   [&gameManager]() { gameManager.onSkyFractureFinished(); });
  QObject::connect(
      &gameManager, &GameManager::stateChanged, &gameManager, [&]() {
        if (gameManager.state() == GameManager::Playing &&
            gameManager.storyActive()) {
          vfxSystem.setVeilGameplayEnabled(gameManager.attackStarted());
        }
        if (gameManager.state() != GameManager::StoryIntro) {
          slidePlayer.stop();
          incidentPlayer.stop();
        }
      });
  QObject::connect(&cinematicPlayer, &CinematicPlayer::cinematicFinished,
                   &gameManager, [&gameManager]() {
                     gameManager.setIntroPhase(GameManager::IntroBriefing);
                   });
  QObject::connect(&gameManager, &GameManager::sandboxResetRequested,
                   &gameManager, [&]() {
                     vfxSystem.clearAll();
                     vfxSystem.setVeilGameplayEnabled(false);
                     alienFleet.clearAll();
                     crashFx.clearAll();
                     invasionDirector.setDebugEnableInExplore(false);
                     invasionDirector.setManualIntensity(-1);
                     railwaySystem.blockTracks(false);
                     railwaySystem.panic(false);
                     railwaySystem.setStationDamaged(0.0f);
                     if (railwaySystem.activeTrainCount() == 0) {
                       railwaySystem.spawnTrainNow(0, false);
                       railwaySystem.spawnTrainNow(1, false);
                     }
                   });

  QObject::connect(&missionSystem, &MissionSystem::missionChanged, &gameManager,
                   &GameManager::autosaveCheckpoint);

  if (app.arguments().contains(QStringLiteral("--test-vehicle")) ||
      app.arguments().contains(QStringLiteral("--test-elevation")) ||
      app.arguments().contains(QStringLiteral("--run-all-tests"))) {
    vehicleCtrl.runDebugCollisionTest();
    vehicleCtrl.runCameraTest(20.0f);
    vehicleCtrl.runCockpitCameraTest();
    vehicleCtrl.runElevationFlyoverTest();
  }
  vehicleCtrl.repairVehicle();
  vehicleCtrl.resetToRoad();

  QQmlApplicationEngine engine;
  engine.addImageProvider(QStringLiteral("incident"),
                          new IncidentImageProvider(&incidentPlayer));
  engine.rootContext()->setContextProperty("textureGen", &textureGen);
  engine.rootContext()->setContextProperty("facadeAtlas", &facadeAtlas);
  engine.rootContext()->setContextProperty("tileManager", &tileManager);
  engine.rootContext()->setContextProperty("elevationSystem",
                                           &loader.elevationSystem());
  engine.rootContext()->setContextProperty("landmarkBuilder", &landmarkBuilder);
  engine.rootContext()->setContextProperty("landmarkAudit",
                                           &loader.landmarkAudit());
  engine.rootContext()->setContextProperty("campusBuilder", &campusBuilder);
  engine.rootContext()->setContextProperty("streetFurniture", &streetFurniture);
  engine.rootContext()->setContextProperty("trafficSystem", &trafficSystem);
  engine.rootContext()->setContextProperty("missionSystem", &missionSystem);
  engine.rootContext()->setContextProperty("checkpointSystem",
                                           &checkpointSystem);
  engine.rootContext()->setContextProperty("dialogueSystem", &dialogueSystem);
  engine.rootContext()->setContextProperty("cutsceneSystem", &cutsceneSystem);
  engine.rootContext()->setContextProperty("eventScheduler", &eventScheduler);
  engine.rootContext()->setContextProperty("minimap", &minimap);
  engine.rootContext()->setContextProperty("carModel", &carModel);
  engine.rootContext()->setContextProperty("crashFx", &crashFx);
  engine.rootContext()->setContextProperty("gameManager", &gameManager);
  engine.rootContext()->setContextProperty("inputRouter", &inputRouter);
  engine.rootContext()->setContextProperty("markerVisibility",
                                           &markerVisibility);
  engine.rootContext()->setContextProperty("cinematicPlayer", &cinematicPlayer);
  engine.rootContext()->setContextProperty("slidePlayer", &slidePlayer);
  engine.rootContext()->setContextProperty("incidentPlayer", &incidentPlayer);
  engine.rootContext()->setContextProperty("vehicleCtrl", &vehicleCtrl);
  engine.rootContext()->setContextProperty("vfxSystem", &vfxSystem);
  engine.rootContext()->setContextProperty("alienFleet", &alienFleet);
  engine.rootContext()->setContextProperty("railwaySystem", &railwaySystem);
  engine.rootContext()->setContextProperty("invasionDirector",
                                           &invasionDirector);
  engine.rootContext()->setContextProperty("damageState", &damageState);
  engine.rootContext()->setContextProperty("act0System", &act0System);
  engine.rootContext()->setContextProperty("navSystem", &navSystem);
  engine.rootContext()->setContextProperty("playerChar", &playerChar);
  engine.rootContext()->setContextProperty("npcSystem", &npcSystem);
  engine.rootContext()->setContextProperty("npcTaskSystem", &npcTaskSystem);
  engine.rootContext()->setContextProperty("roadObstacles", &roadObstacles);
  engine.rootContext()->setContextProperty("audioManager", &audioManager);
#ifdef ENABLE_RACE_MODE
  race::RaceManager raceManager;
  raceManager.initialize(&loader, &streetFurniture);
  engine.rootContext()->setContextProperty("raceManager", &raceManager);
  engine.rootContext()->setContextProperty(
      "raceModeQmlUrl",
      QStringLiteral(
          "qrc:/qt/qml/KolkataRace/qml/racemode/RaceModeOverlay.qml"));
#endif

  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

  engine.loadFromModule("KolkataEscape", "Scene");

  if (!engine.rootObjects().isEmpty()) {
    if (QQuickWindow *win =
            qobject_cast<QQuickWindow *>(engine.rootObjects().first())) {
      incidentPlayer.setTargetWindow(win);
      if (QQuickItem *v3d =
              win->findChild<QQuickItem *>(QStringLiteral("view3dItem"))) {
        incidentPlayer.setView3DItem(v3d);
      }
#ifdef ENABLE_RACE_MODE
      raceManager.attachWindow(win);
#endif
    }
  }

  if (app.arguments().contains("--test-station-part-a")) {
    QTimer::singleShot(4500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        QObject *rootObj = roots.first();
        QQuickWindow *win = qobject_cast<QQuickWindow *>(rootObj);
        if (win) {
          gameManager.startExploreMap(QStringLiteral("jadavpur_station"));
          rootObj->setProperty("drivingMode", false);
          // Spot over Jadavpur Station platforms, shops, forecourt & EMU train
          const QVector3D sp = railwaySystem.stationPlatformSpot();
          rootObj->setProperty("camPos", sp);
          // View3D camera looks along -Z, so yaw = stationYawDeg + 180 looks
          // along +stationFwd
          rootObj->setProperty("yaw", railwaySystem.stationYawDeg() - 164.0f);
          rootObj->setProperty("pitch", -15.0f);
          rootObj->setProperty("showStationSchedule", true);
          railwaySystem.spawnTrainNow(0, false);
          railwaySystem.spawnTrainNow(1, false);
          railwaySystem.toggleCrossingTest();
          QTimer::singleShot(2500, [win]() {
            QImage img = win->grabWindow();
            img.save("station_part_a_capture.png");
            qInfo() << "[StationPartA] Saved screenshot to "
                       "station_part_a_capture.png size:"
                    << img.size();
            QCoreApplication::exit(0);
          });
          return;
        }
      }
      QCoreApplication::exit(1);
    });
  }

  if (app.arguments().contains("--test-cockpit-screenshot")) {
    QTimer::singleShot(2500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        QQuickWindow *win = qobject_cast<QQuickWindow *>(roots.first());
        if (win) {
          vehicleCtrl.setCameraMode(1); // Cockpit
          QTimer::singleShot(1500, [win]() {
            QImage img = win->grabWindow();
            img.save("cockpit_view_capture.png");
            qInfo() << "[TEST SCREENSHOT] Saved cockpit view to "
                       "cockpit_view_capture.png size:"
                    << img.size();
            QCoreApplication::exit(0);
          });
          return;
        }
      }
      QCoreApplication::exit(1);
    });
  }

  if (app.arguments().contains("--test-finale-screenshots")) {
    QTimer::singleShot(8500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        QObject *rootObj = roots.first();
        QQuickWindow *win = qobject_cast<QQuickWindow *>(rootObj);
        if (win) {
          // Exercise camera toggle before finale to verify view3d.camera binding stays intact
          vehicleCtrl.setCameraMode(1);
          vehicleCtrl.setCameraMode(0);
          gameManager.beginFinalBossEncounter();
          const QString outDir =
              (app.arguments().size() > 2 &&
               !app.arguments().at(2).startsWith("--"))
                  ? app.arguments().at(2)
                  : QStringLiteral(".");
          struct Shot { float timeSec; const char *name; };
          static const Shot shots[] = {
              {0.95f,  "finale_p0_kael_arrival.png"},
              {4.80f,  "finale_p1_kael_charge.png"},
              {7.65f,  "finale_p2_vajra_arrival.png"},
              {12.45f, "finale_p3_clash.png"},
              {18.20f, "finale_p4_beam_support.png"},
              {26.05f, "finale_p6_finisher.png"},
              {32.50f, "finale_p8_victory.png"}
          };
          auto captureNext = std::make_shared<std::function<void(int)>>();
          *captureNext = [win, &gameManager, outDir, captureNext](int idx) {
            if (idx >= 7) {
              QCoreApplication::exit(0);
              return;
            }
            const Shot s = shots[idx];
            gameManager.setFinalBossTimeForTest(s.timeSec);
            QTimer::singleShot(180, [win, outDir, s, idx, captureNext]() {
              const QString path = outDir + "/" + QLatin1String(s.name);
              QImage img = win->grabWindow();
              img.save(path);
              qInfo() << "[FinaleTest] Saved" << path << "time=" << s.timeSec << "size:" << img.size();
              (*captureNext)(idx + 1);
            });
          };
          (*captureNext)(0);
          return;
        }
      }
      QCoreApplication::exit(1);
    });
  }

  if (app.arguments().contains("--test-landmark-audit")) {
    QTimer::singleShot(6500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      if (roots.isEmpty()) {
        QCoreApplication::exit(1);
        return;
      }
      QObject *rootObj = roots.first();
      QQuickWindow *win = qobject_cast<QQuickWindow *>(rootObj);
      auto &audit = loader.landmarkAudit();
      const int count = audit.galleryCount();
      int kpcIdx = -1;
      for (int i = 0; i < count; ++i) {
        const QVariantMap info = audit.currentGalleryInfo();
        qInfo() << "[GalleryCheck]" << (i + 1) << "/" << count
                << info.value("id").toString()
                << "status:" << info.value("status").toString() << "cam:("
                << info.value("camX").toFloat() << info.value("camY").toFloat()
                << info.value("camZ").toFloat() << ")"
                << "road:" << info.value("roadName").toString()
                << info.value("roadDistM").toFloat() << "m";
        if (info.value("id").toString() == QLatin1String("kpc_hospital")) {
          kpcIdx = i;
        }
        audit.nextGalleryLocation();
      }
      if (kpcIdx >= 0) {
        while (audit.galleryIndex() != kpcIdx) {
          audit.nextGalleryLocation();
        }
      }
      rootObj->setProperty("galleryMode", true);
      QMetaObject::invokeMethod(rootObj, "activateGalleryView");
      QTimer::singleShot(2500, [rootObj, win, &audit, &app]() {
        if (win) {
          const QString outPath =
              app.arguments().size() > 2 &&
                      !app.arguments().at(2).startsWith("--")
                  ? app.arguments().at(2)
                  : QStringLiteral("kpc_gallery_capture.png");
          QImage img = win->grabWindow();
          img.save(outPath);
          qInfo() << "[GalleryCheck] Saved KPC gallery screenshot to" << outPath
                  << "size:" << img.size() << "tris:" << audit.triangleCount()
                  << "zones:" << audit.pickupZones().size();
        }
        rootObj->setProperty("galleryMode", false);
        rootObj->setProperty("drivingMode", true);
        QTimer::singleShot(2500, []() { QCoreApplication::exit(0); });
      });
    });
  }

  if (app.arguments().contains("--test-mission-map")) {
    QTimer::singleShot(7000, [&]() {
      const int total = missionSystem.missionCount();
      for (int i = 0; i < total; ++i) {
        qInfo() << "[MissionSkipCheck]" << missionSystem.distanceDebugLine();
        missionSystem.skipCurrentMission();
      }
      missionSystem.restartCampaign();
      QTimer::singleShot(2000, []() { QCoreApplication::exit(0); });
    });
  }

  if (app.arguments().contains("--test-pickup-polish")) {
    // Wait 10.5s so tiles & steady Driving Mode 60+ FPS print cleanly BEFORE
    // grabWindow()
    QTimer::singleShot(10500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      QQuickWindow *win = !roots.isEmpty()
                              ? qobject_cast<QQuickWindow *>(roots.first())
                              : nullptr;
      missionSystem.restartCampaign();
      const float tx = missionSystem.targetEastM();
      const float tz = -missionSystem.targetNorthM();
      for (int i = 0; i < 8; ++i) {
        missionSystem.update(tx, 0.0f, tz, 32.0f, 0.25f);
      }
      const QString afterFast = missionSystem.missionId();
      for (int i = 0; i < 8; ++i) {
        missionSystem.update(tx, 0.0f, tz, 12.0f, 0.25f);
      }
      const QString afterSlow = missionSystem.missionId();
      const float tx2 = missionSystem.targetEastM();
      const float tz2 = -missionSystem.targetNorthM();
      missionSystem.setOnFootMode(true);
      for (int i = 0; i < 8; ++i) {
        missionSystem.update(tx2 + 6.0f, 0.0f, tz2, 0.0f, 0.25f);
      }
      const QString afterFootFar = missionSystem.missionId();
      for (int i = 0; i < 8; ++i) {
        missionSystem.update(tx2 + 2.0f, 0.0f, tz2, 0.0f, 0.25f);
      }
      const QString afterFootNear = missionSystem.missionId();
      missionSystem.setOnFootMode(false);
      missionSystem.restartCampaign();
      qInfo() << "[PickupTriggerTest] fast(32kmh):" << afterFast
              << "| slow(<20kmh,1.5s):" << afterSlow
              << "| onFoot(6m):" << afterFootFar
              << "| onFoot(2m,1.5s):" << afterFootNear
              << "| markers:" << missionSystem.minimapMarkers().size();
      if (win && app.arguments().size() > 2 &&
          !app.arguments().at(2).startsWith("--")) {
        // Aim camera South-East down Raja S.C. Mullick Rd so the active Gold
        // disc + 80m beam + GPS are visible
        if (roots.first()->property("drivingMode").toBool()) {
          roots.first()->setProperty("drivingMode", false);
        }
        roots.first()->setProperty("camPos", QVector3D(-105.0f, 18.0f, -65.0f));
        roots.first()->setProperty("yaw", 164.0f);
        roots.first()->setProperty("pitch", -8.0f);
        missionSystem.updateCameraDistance(-105.0f, 18.0f, -65.0f);
        QTimer::singleShot(350, [win, &app]() {
          win->grabWindow().save(app.arguments().at(2));
          qInfo() << "[PickupVisualCheck] Saved screenshot to"
                  << app.arguments().at(2);
          QCoreApplication::exit(0);
        });
      } else {
        QCoreApplication::exit(0);
      }
    });
  }

  if (app.arguments().contains("--test-minimap-gps")) {
    // Warm up 13.5 s in Driving Mode to record steady FPS after 42-tile
    // startup, then exercise suite
    QTimer::singleShot(13500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      QQuickWindow *win = !roots.isEmpty()
                              ? qobject_cast<QQuickWindow *>(roots.first())
                              : nullptr;

      // 1. Check cache files (4 zooms) & destinations
      qInfo() << "[MinimapTest] BaseMaps:" << minimap.currentBaseMapUrl()
              << "| Destinations:" << minimap.destinations().size();

      // 2. Route to KPC Medical College from JU Gate 3
      minimap.setDestinationById(QStringLiteral("kpc_hospital"));
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), 35.0f, 0.1f);
      const QVariantMap kpcSummary = minimap.routeDebugSummary();
      qInfo() << "[MinimapTest] KPC Route:" << kpcSummary;

      // 3. Longer route crossing flyover ramps (Dhakuria Flyover North)
      minimap.setDestinationById(QStringLiteral("dhakuria_flyover_north"));
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), 45.0f, 0.1f);
      qInfo() << "[MinimapTest] Flyover Route:" << minimap.routeDebugSummary();

      // 4. Test wrong-turn > 25m auto-reroute & blocked-edge reroute (back to
      // KPC)
      minimap.setDestinationById(QStringLiteral("kpc_hospital"));
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), 40.0f, 0.1f);
      const int blockEdge = minimap.edgeOnActiveRoute();
      // Advance dt > 1.0s cooldown and move > 25m off-route onto another street
      minimap.update(vehicleCtrl.posX() + 55.0f, vehicleCtrl.posY(),
                     vehicleCtrl.posZ(), vehicleCtrl.yawDeg(), 40.0f, 1.2f);
      const bool reroutedOffRoute = minimap.isRerouting();
      if (blockEdge >= 0) {
        minimap.setBlockedEdges(QVariantList{blockEdge});
      }
      const bool reroutedBlocked = minimap.isRerouting();

      // 5. Overlay API checks
      minimap.addMarker(QStringLiteral("test_hosp"), QStringLiteral("hospital"),
                        184.4f, -307.3f, QStringLiteral("KPC Triage"));
      minimap.setDangerZones(QVariantList{QVariantMap{{"id", "dz1"},
                                                      {"east_m", -90.0f},
                                                      {"north_m", 60.0f},
                                                      {"radius_m", 45.0f}}});
      minimap.setEnemyBlips(QVariantList{QVariantMap{
          {"id", "drone1"}, {"east_m", -70.0f}, {"north_m", 20.0f}}});
      minimap.removeMarker(QStringLiteral("test_hosp"));

      // Restore clean live car pose & route ahead (Dhakuria Flyover North) so
      // 3D chevrons lead ahead of car
      minimap.setBlockedEdges(QVariantList{});
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), 0.0f, 1.2f);
      minimap.setDestinationById(QStringLiteral("dhakuria_flyover_north"));
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), 0.0f, 0.1f);

      // Check live steering & telemetry updates (simulate W+D right turn & W+A
      // left turn)
      minimap.cancelRoute();
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), 0.0f, 0.2f);
      const QString idleStreet = minimap.currentStreetName();
      minimap.setDestinationById(QStringLiteral("dhakuria_flyover_north"));
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     28.0f, 44.0f, 0.2f);
      const QString turnRightCompass = minimap.compassCardinal();
      const float liveSpd = minimap.liveSpeedKmh();
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     -35.0f, 38.0f, 0.2f);
      const QString turnLeftCompass = minimap.compassCardinal();
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), 0.0f, 0.2f);

      // Toggle zoom / orientation checks (North-Up default -> Heading-Up ->
      // back to North-Up)
      const bool defaultNorthUp = !minimap.headingUp();
      minimap.toggleOrientation(); // -> Heading-Up
      const bool headingUpOk = minimap.headingUp();
      minimap.toggleOrientation(); // -> back to North-Up so rotating arrow is
                                   // active
      minimap.zoomIn();
      const int zoomedIn = minimap.zoomLevel();
      minimap.zoomOut();

      // Simulate actual car driving forward + turning LEFT onto open Raja S.C.
      // Mullick Road so we visually verify car arrow rotates & moves cleanly!
      vehicleCtrl.setThrottleInput(true);
      for (int step = 0; step < 55; ++step) {
        vehicleCtrl.update(1.0f / 60.0f, false);
      }
      vehicleCtrl.setSteerLeftInput(true);
      for (int step = 0; step < 35; ++step) {
        vehicleCtrl.update(1.0f / 60.0f, false);
      }
      vehicleCtrl.resetInputs();
      minimap.update(vehicleCtrl.posX(), vehicleCtrl.posY(), vehicleCtrl.posZ(),
                     vehicleCtrl.yawDeg(), vehicleCtrl.speedKmh(), 0.1f);

      qInfo() << "[MinimapTest] offRouteReroute:" << reroutedOffRoute
              << "| blockedEdgeReroute:" << reroutedBlocked
              << "| defaultNorthUp:" << defaultNorthUp
              << "| headingUpToggle:" << headingUpOk << "| zoomIn:" << zoomedIn
              << "| chevronsTris:" << minimap.chevronTriangleCount()
              << "| idleStreet:" << idleStreet
              << "| liveVehicles:" << minimap.liveVehicles().size()
              << "| liveTelemetry:(44kmh," << turnRightCompass << "/"
              << turnLeftCompass << "->" << liveSpd << ")"
              << "| drivenPose:(" << vehicleCtrl.posX() << ","
              << -vehicleCtrl.posZ() << "yaw=" << vehicleCtrl.yawDeg()
              << "deg)";

      QObject *rootObj = !roots.isEmpty() ? roots.first() : nullptr;
      if (win) {
        const QString outDir = (app.arguments().size() > 2 &&
                                !app.arguments().at(2).startsWith("--"))
                                   ? app.arguments().at(2)
                                   : QStringLiteral("minimap_test");
        QTimer::singleShot(300, [win, outDir, &vehicleCtrl, rootObj]() {
          win->grabWindow().save(outDir + QStringLiteral("_driving.png"));
          qInfo() << "[MinimapTest] Saved driving screenshot to"
                  << (outDir + QStringLiteral("_driving.png"));
          // Switch to First-Person Cockpit View to verify dashboard
          // infotainment GPS display
          vehicleCtrl.setCameraMode(1);
          QTimer::singleShot(350, [win, outDir, rootObj]() {
            win->grabWindow().save(outDir + QStringLiteral("_cockpit.png"));
            qInfo() << "[MinimapTest] Saved cockpit screenshot to"
                    << (outDir + QStringLiteral("_cockpit.png"));
            // Open expanded 5 km full map (Tab) and capture to verify live
            // position & direction arrow
            if (rootObj) {
              rootObj->setProperty("showFullMap", true);
            }
            QTimer::singleShot(250, [win, outDir]() {
              win->grabWindow().save(outDir + QStringLiteral("_fullmap.png"));
              qInfo() << "[MinimapTest] Saved fullmap screenshot to"
                      << (outDir + QStringLiteral("_fullmap.png"));
              QCoreApplication::exit(0);
            });
          });
        });
      } else {
        QCoreApplication::exit(0);
      }
    });
  }

  if (app.arguments().contains("--test-crash-realism")) {
    QTimer::singleShot(10500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      QQuickWindow *win = !roots.isEmpty()
                              ? qobject_cast<QQuickWindow *>(roots.first())
                              : nullptr;

      // 1. Resting / low-speed (< 12 km/h) contact must cause ZERO damage
      vehicleCtrl.repairVehicle();
      vehicleCtrl.resetToRoad();
      vehicleCtrl.setDamageDifficultyScale(1.0f);
      // Low-speed nudge ~8 km/h toward JU boundary wall
      vehicleCtrl.setThrottleInput(true);
      for (int i = 0; i < 16; ++i)
        vehicleCtrl.update(1.0f / 60.0f, false);
      vehicleCtrl.resetInputs();
      const float hpAfterLowSpeed = vehicleCtrl.health();

      // 2. 70 km/h Lamp Post impact -> bends & falls + sparks
      bool lampFallTested = false;
      if (!streetFurniture.allLamps().empty()) {
        const auto &lamp = streetFurniture.allLamps().front();
        lampFallTested = streetFurniture.hitLampPost(lamp.pos.x(), lamp.pos.z(),
                                                     72.0f, 0.0f, -1.0f);
        streetFurniture.tick(0.60f);
        crashFx.emitLampHit(lamp.pos.x(), lamp.pos.y(), lamp.pos.z(), 0.72f,
                            true);
      }

      // 3. 60 km/h Side hit into a tree -> sideways dent + leaves/bark
      vehicleCtrl.repairVehicle();
      vehicleCtrl.resetToRoad();
      if (!streetFurniture.allStreetTrees().empty()) {
        const QPointF &tp = streetFurniture.allStreetTrees().front();
        crashFx.emitTreeHit(static_cast<float>(tp.x()), 0.0f,
                            static_cast<float>(-tp.y()), 0.6f);
      }

      // 4. ~120 km/h Head-on into campus boundary wall / building (TURBO run-up
      // along Raja S.C. Mullick Rd)
      vehicleCtrl.repairVehicle();
      vehicleCtrl.resetToRoad();
      vehicleCtrl.setDamageDifficultyScale(1.0f);
      // Drive in TURBO straight to build ~120 km/h, then turn right into JU
      // Campus Boundary Wall
      vehicleCtrl.cycleDriveMode(); // Sport
      vehicleCtrl.cycleDriveMode(); // Turbo
      vehicleCtrl.setThrottleInput(true);
      for (int i = 0; i < 120; ++i)
        vehicleCtrl.update(1.0f / 60.0f, false);
      vehicleCtrl.setSteerRightInput(true);
      for (int i = 0; i < 32; ++i)
        vehicleCtrl.update(1.0f / 60.0f, false);
      vehicleCtrl.setSteerRightInput(false);
      for (int i = 0; i < 95; ++i)
        vehicleCtrl.update(1.0f / 60.0f, false);
      vehicleCtrl.resetInputs();

      const float hpAfterCrash = vehicleCtrl.health();
      const float frontDmg = vehicleCtrl.frontDamage();
      const float crackLvl = vehicleCtrl.crackLevel();
      const float bonnetPop = vehicleCtrl.bonnetPopDeg();
      const int particles = crashFx.activeParticleCount();

      qInfo() << "[CrashTest] lowSpeedHP:" << hpAfterLowSpeed
              << "| lampFallTested:" << lampFallTested
              << "| afterHighSpeedHP:" << hpAfterCrash
              << "| frontDmg:" << frontDmg << "| crackLevel:" << crackLvl
              << "| bonnetPopDeg:" << bonnetPop << "| particles:" << particles;

      const QString outDir = (app.arguments().size() > 2 &&
                              !app.arguments().at(2).startsWith("--"))
                                 ? app.arguments().at(2)
                                 : QStringLiteral("crash_test");
      if (win) {
        QTimer::singleShot(80, [win, outDir, &vehicleCtrl]() {
          win->grabWindow().save(outDir + QStringLiteral("_chase.png"));
          qInfo() << "[CrashTest] Saved chase screenshot to"
                  << (outDir + QStringLiteral("_chase.png"));
          vehicleCtrl.setCameraMode(1); // Cockpit view
          QTimer::singleShot(250, [win, outDir, &vehicleCtrl]() {
            win->grabWindow().save(outDir + QStringLiteral("_cockpit.png"));
            qInfo() << "[CrashTest] Saved cockpit screenshot to"
                    << (outDir + QStringLiteral("_cockpit.png"));
            // Test Sandbox R Repair
            vehicleCtrl.repairVehicle();
            qInfo() << "[CrashTest] afterRepairHP:" << vehicleCtrl.health()
                    << "frontDmg:" << vehicleCtrl.frontDamage()
                    << "crackLevel:" << vehicleCtrl.crackLevel();
            QCoreApplication::exit(0);
          });
        });
      } else {
        QCoreApplication::exit(0);
      }
    });
  }

  if (app.arguments().contains("--test-main-menu-flow")) {
    QTimer::singleShot(9500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      QQuickWindow *win = !roots.isEmpty()
                              ? qobject_cast<QQuickWindow *>(roots.first())
                              : nullptr;
      const QString outDir = (app.arguments().size() > 2 &&
                              !app.arguments().at(2).startsWith("--"))
                                 ? app.arguments().at(2)
                                 : QStringLiteral("menu_test");

      const bool startsInMainMenu =
          (gameManager.state() == GameManager::MainMenu);
      cinematicPlayer.printShotSchedule();
      if (win) {
        win->grabWindow().save(outDir + QStringLiteral("_mainmenu.png"));
        qInfo() << "[MenuTest] Saved MainMenu screenshot to"
                << (outDir + QStringLiteral("_mainmenu.png"));
      }

      // Story Mode -> New Game (Slot 1, Normal) -> Loading -> Cinematic
      gameManager.startNewGame(1, GameManager::Normal);
      QTimer::singleShot(2400, [win, outDir, &gameManager, &slidePlayer,
                                &incidentPlayer, startsInMainMenu]() {
        if (win) {
          win->grabWindow().save(outDir + QStringLiteral("_cinematic.png"));
          qInfo() << "[MenuTest] Saved Cinematic screenshot to"
                  << (outDir + QStringLiteral("_cinematic.png"));
        }
        const bool inCinematic =
            (gameManager.state() == GameManager::StoryIntro);

        // Simulate holding Esc for 1.0 s to skip slides/cinematic -> Briefing
        slidePlayer.updateSkipHold(true, 1.1f);
        incidentPlayer.updateSkipHold(true, 1.1f);
        const bool inBriefing =
            (gameManager.state() == GameManager::StoryIntro &&
             gameManager.introPhase() == GameManager::IntroBriefing);

        QTimer::singleShot(500, [win, outDir, &gameManager, startsInMainMenu,
                                 inCinematic, inBriefing]() {
          if (win) {
            win->grabWindow().save(outDir + QStringLiteral("_briefing.png"));
            qInfo() << "[MenuTest] Saved Briefing screenshot to"
                    << (outDir + QStringLiteral("_briefing.png"));
          }
          // Begin -> Playing -> Save -> Back to Main Menu -> Continue ->
          // Explore Map
          gameManager.finishBriefingAndStartPrologue();
          const bool inPlaying = (gameManager.state() == GameManager::Playing);
          const bool saved = gameManager.saveCurrentSlot();
          gameManager.returnToMainMenu();
          const bool backToMenu =
              (gameManager.state() == GameManager::MainMenu);
          const bool continued = gameManager.continueSlot(1);
          gameManager.startExploreMap(QStringLiteral("ju_gate"));
          const bool inExplore =
              (gameManager.state() == GameManager::ExploreMap);
          gameManager.returnToMainMenu();

          qInfo() << "[MenuTest] startsInMainMenu:" << startsInMainMenu
                  << "| inCinematic:" << inCinematic
                  << "| skipToBriefing:" << inBriefing
                  << "| beginToPlaying:" << inPlaying << "| saved:" << saved
                  << "| backToMenu:" << backToMenu
                  << "| continued:" << continued << "| inExplore:" << inExplore
                  << "| hasAnySave:" << gameManager.hasAnySave();
          QCoreApplication::exit(0);
        });
      });
    });
  }

  if (app.arguments().contains("--test-repair-after-menu")) {
    QTimer::singleShot(9500, [&]() {
      QList<QObject *> roots = engine.rootObjects();
      QObject *rootObj = !roots.isEmpty() ? roots.first() : nullptr;
      QQuickWindow *win = qobject_cast<QQuickWindow *>(rootObj);
      const QString outDir = (app.arguments().size() > 2 &&
                              !app.arguments().at(2).startsWith("--"))
                                 ? app.arguments().at(2)
                                 : QStringLiteral("repair_test");

      // Check Menu Markers & 1280x720 + 1920x1080 hard-edge fix
      const bool menuMarkersHidden = !markerVisibility.worldMarkersVisible() &&
                                     !markerVisibility.routeChevronsVisible();
      if (win) {
        win->resize(1280, 720);
        QCoreApplication::processEvents();
        win->grabWindow().save(outDir + QStringLiteral("_menu_1280x720.png"));
        win->resize(1920, 1080);
        QCoreApplication::processEvents();
        win->grabWindow().save(outDir + QStringLiteral("_menu_1920x1080.png"));
        win->resize(1280, 800);
        QCoreApplication::processEvents();
      }

      // 1. Explore Map -> F2 -> W drives (real QKeyEvent sent through
      // QQuickWindow / InputRouter!)
      gameManager.startExploreMap(QStringLiteral("ju_gate"));
      const bool exploreMarkersHidden =
          !markerVisibility.worldMarkersVisible() &&
          !markerVisibility.routeChevronsVisible();
      QCoreApplication::processEvents();

      auto sendKey = [&](Qt::Key k, bool press) {
        if (!win)
          return;
        QKeyEvent ev(press ? QEvent::KeyPress : QEvent::KeyRelease, k,
                     Qt::NoModifier);
        QCoreApplication::sendEvent(win, &ev);
        QCoreApplication::processEvents();
      };

      // Toggle F2 to enter sandbox car driving & F7 debug panel
      sendKey(Qt::Key_F2, true);
      sendKey(Qt::Key_F2, false);
      sendKey(Qt::Key_F7, true);
      sendKey(Qt::Key_F7, false);
      inputRouter.printDiagnostics(QStringLiteral("Explore+F2"));

      sendKey(Qt::Key_W, true);
      for (int i = 0; i < 45; ++i)
        vehicleCtrl.update(1.0f / 60.0f, false);
      const float exploreSpd = vehicleCtrl.speedKmh();
      const bool exploreThrottleHeld = vehicleCtrl.keyThrottle();
      if (win) {
        win->grabWindow().save(outDir +
                               QStringLiteral("_explore_f2_driving.png"));
      }
      sendKey(Qt::Key_W, false);

      // 2. Back to Menu & start Story New Game 3 times (verifying default skips
      // old intro -> Briefing -> Begin -> Playing + driving works!)
      bool story3xOk = true;
      float storySpd = 0.0f;
      bool defaultGoesStraightToBriefing = false;
      bool playingMarkersShown = false;
      for (int cycle = 0; cycle < 3; ++cycle) {
        gameManager.returnToMainMenu();
        gameManager.startNewGame(1, GameManager::Normal);
        if (cycle == 0) {
          defaultGoesStraightToBriefing =
              (gameManager.state() == GameManager::StoryIntro &&
               gameManager.introPhase() == GameManager::IntroBriefing);
        }
        gameManager.finishBriefingAndStartPrologue();
        QCoreApplication::processEvents();
        if (cycle == 0) {
          playingMarkersShown = markerVisibility.worldMarkersVisible();
        }
        sendKey(Qt::Key_W, true);
        for (int i = 0; i < 30; ++i)
          vehicleCtrl.update(1.0f / 60.0f, false);
        storySpd = vehicleCtrl.speedKmh();
        if (!vehicleCtrl.keyThrottle() || storySpd < 10.0f ||
            inputRouter.activeTarget() != QLatin1String("car")) {
          story3xOk = false;
        }
        sendKey(Qt::Key_W, false);
      }
      inputRouter.printDiagnostics(QStringLiteral("Story3xDone"));

      qInfo() << "[RepairTest] menuMarkersHidden:" << menuMarkersHidden
              << "| exploreMarkersHidden:" << exploreMarkersHidden
              << "| playingMarkersShown:" << playingMarkersShown
              << "| exploreThrottleHeld:" << exploreThrottleHeld
              << "| exploreSpd:" << exploreSpd
              << "| deliveredKeys:" << inputRouter.deliveredKeyCount()
              << "| defaultStraightToBriefing:" << defaultGoesStraightToBriefing
              << "| story3xDriveOk:" << story3xOk << "| storySpd:" << storySpd;
      QCoreApplication::exit(0);
    });
  }

  if (app.arguments().contains("--profile-intro")) {
    QTimer::singleShot(9000, [&]() {
      cinematicPlayer.printShotSchedule();
      gameManager.replayIntroCinematic();
      QObject::connect(
          &incidentPlayer, &IncidentPlayer::incidentFinished, &app, []() {
            qInfo() << "[ProfileIntro] Full New Intro Incident completed.";
            QCoreApplication::exit(0);
          });
    });
  }

  if (app.arguments().contains("--test-new-intro")) {
    auto testStarted = std::make_shared<bool>(false);
    auto launchTest = [testStarted, &app, &engine, &gameManager, &slidePlayer,
                       &incidentPlayer]() {
      if (*testStarted)
        return;
      *testStarted = true;
      QList<QObject *> roots = engine.rootObjects();
      QQuickWindow *win = !roots.isEmpty()
                              ? qobject_cast<QQuickWindow *>(roots.first())
                              : nullptr;
      const QString outDir = (app.arguments().size() > 2 &&
                              !app.arguments().at(2).startsWith("--"))
                                 ? app.arguments().at(2)
                                 : QStringLiteral("new_intro_test");
      QDir().mkpath(QFileInfo(outDir).absolutePath());

      qInfo() << "[NewIntroTest] Starting New Game (Slot 1, Normal) -> Story "
                 "Slides...";
      gameManager.startNewGame(1, GameManager::Normal);

      // Capture slide 1 (3.2s), jump to Slide 3 ("Prof. Sen (phone)") to
      // capture talking dialogue, then Slide 6 ("Mira"), then hold skip ->
      // Loading Screen & Incident
      QTimer::singleShot(3200, [win, outDir, &slidePlayer]() {
        if (win)
          win->grabWindow().save(outDir + QStringLiteral("_slides.png"));
        slidePlayer.jumpToSlide(2);
        QTimer::singleShot(900, [win, outDir, &slidePlayer]() {
          if (win)
            win->grabWindow().save(outDir + QStringLiteral("_slides_sen.png"));
          slidePlayer.jumpToSlide(5);
          QTimer::singleShot(900, [win, outDir, &slidePlayer]() {
            if (win)
              win->grabWindow().save(outDir +
                                     QStringLiteral("_slides_mira.png"));
            qInfo() << "[NewIntroTest] Saved anime+3D slide captures; holding "
                       "Esc -> Loading screen & Incident...";
            slidePlayer.updateSkipHold(true, 1.1f);
            QTimer::singleShot(250, [win, outDir]() {
              if (win)
                win->grabWindow().save(outDir + QStringLiteral("_loading.png"));
            });
          });
        });
      });

      auto shotsScheduled = std::make_shared<bool>(false);
      QObject::connect(
          &incidentPlayer, &IncidentPlayer::modeChanged, &app,
          [win, outDir, shotsScheduled, &incidentPlayer]() {
            if (incidentPlayer.mode() == IncidentPlayer::ModePlayingBaked &&
                !*shotsScheduled) {
              *shotsScheduled = true;
              // Verify 0..689 baked frames on disk and cache size < 200 MB
              int missingCount = 0;
              for (int i = 0; i < incidentPlayer.totalFrames(); ++i) {
                const QString fp =
                    QStringLiteral("cache/intro_frames/frame_%1.jpg")
                        .arg(i, 4, 10, QChar('0'));
                if (!QFileInfo::exists(fp) || QFileInfo(fp).size() <= 0) {
                  missingCount++;
                }
              }
              qInfo().nospace()
                  << "[NewIntroTest] Cache Check: totalFrames="
                  << incidentPlayer.totalFrames()
                  << " | missingFrames=" << missingCount << " | cacheSizeMb="
                  << QString::number(incidentPlayer.cacheSizeMb(), 'f', 2)
                  << " | cacheValid=" << incidentPlayer.cacheValid();

              QTimer::singleShot(7000, [win, outDir]() {
                if (win)
                  win->grabWindow().save(
                      outDir + QStringLiteral("_incident_portal.png"));
              });
              QTimer::singleShot(11200, [win, outDir]() {
                if (win)
                  win->grabWindow().save(outDir +
                                         QStringLiteral("_incident_ship.png"));
              });
              QTimer::singleShot(14500, [win, outDir]() {
                if (win)
                  win->grabWindow().save(
                      outDir + QStringLiteral("_incident_armada.png"));
              });
              QTimer::singleShot(18500, [win, outDir]() {
                if (win)
                  win->grabWindow().save(outDir +
                                         QStringLiteral("_incident_crack.png"));
              });
              QTimer::singleShot(23600, [win, outDir]() {
                if (win)
                  win->grabWindow().save(outDir +
                                         QStringLiteral("_incident_slam.png"));
              });
            }
          });

      auto passIndex = std::make_shared<int>(0);
      QObject::connect(
          &incidentPlayer, &IncidentPlayer::incidentFinished, &app,
          [win, outDir, passIndex, &gameManager, &slidePlayer,
           &incidentPlayer]() {
            if (*passIndex == 0) {
              *passIndex = 1;
              QTimer::singleShot(2200, [win, outDir, &gameManager, &slidePlayer,
                                        &incidentPlayer]() {
                if (win)
                  win->grabWindow().save(outDir +
                                         QStringLiteral("_briefing.png"));
                const bool inBriefing =
                    (gameManager.state() == GameManager::StoryIntro &&
                     gameManager.introPhase() == GameManager::IntroBriefing);
                qInfo() << "[NewIntroTest] InBriefing after incident:"
                        << inBriefing << "| Testing F17 replay cache reuse...";
                gameManager.replayIntroCinematic(false);
                // Skip slides immediately to test cached warmup loading screen
                // -> baked replay
                QTimer::singleShot(250, [&slidePlayer, &gameManager,
                                         &incidentPlayer]() {
                  slidePlayer.updateSkipHold(true, 1.1f);
                  QTimer::singleShot(1400, [&gameManager, &incidentPlayer]() {
                    const bool reusedCacheDirectly =
                        (incidentPlayer.mode() ==
                             IncidentPlayer::ModePlayingBaked &&
                         incidentPlayer.cacheValid());
                    qInfo()
                        << "[NewIntroTest] Replay reused baked cache directly:"
                        << reusedCacheDirectly;
                    gameManager.finishBriefingAndStartPrologue();
                    qInfo() << "[NewIntroTest] Final State (Playing=3):"
                            << gameManager.state();
                    QCoreApplication::exit(0);
                  });
                });
              });
            }
          });
    };

    auto *waitTimer = new QTimer(&app);
    waitTimer->setInterval(250);
    QObject::connect(waitTimer, &QTimer::timeout, &app,
                     [waitTimer, &tileManager, launchTest]() {
                       if (tileManager.initialLoadingDone()) {
                         waitTimer->stop();
                         QTimer::singleShot(1000, launchTest);
                       }
                     });
    waitTimer->start();
  }

  if (app.arguments().contains("--test-framework")) {
    auto *fwTimer = new QTimer(&app);
    fwTimer->setInterval(250);
    QObject::connect(fwTimer, &QTimer::timeout, &app, [&, fwTimer]() {
      if (!tileManager.initialLoadingDone())
        return;
      fwTimer->stop();

      bool allOk = true;
      for (int diff = 0; diff <= 2; ++diff) {
        gameManager.startNewGame(1, diff);
        gameManager.finishBriefingAndStartPrologue();

        // Part D: Begin -> Act 0 (no mission card, no pickup circles) -> 8
        // beats -> Shelter -> Act 1 -> Mission 1
        const bool act0Ok =
            act0System.active() && !markerVisibility.worldMarkersVisible();
        for (int b = 0; b < 8; ++b)
          act0System.skipCurrentBeat();
        act0System.finishAct0ToAct1();
        missionSystem.beginPrologueSequence();

        const float expectedTimer =
            (diff == 0) ? 135.0f : ((diff == 2) ? 72.0f : 90.0f);
        const float expectedWarn =
            (diff == 0) ? 4.5f : ((diff == 2) ? 2.0f : 3.0f);
        const bool timerOk =
            std::abs(missionSystem.scaledTimeLimitSec() - expectedTimer) < 0.5f;
        const bool warnOk =
            std::abs(eventScheduler.warningDurationSec() - expectedWarn) < 0.1f;

        // Verify Prologue Walk starts with ZERO markers/circles/arrows
        const bool prologueNoMarkers =
            act0Ok &&
            (missionSystem.sequencePhase() == MissionSystem::SeqPrologueWalk) &&
            !markerVisibility.worldMarkersVisible() &&
            !markerVisibility.routeChevronsVisible() &&
            markerVisibility.checkMarkerRule();

        // Advance Prologue -> BriefingDialogue -> CameraReveal -> MissionCard
        // -> MarkerReveal -> ActiveStep
        missionSystem.skipSequencePhase(); // -> BriefingDialogue
        const bool dlgOk = dialogueSystem.active();
        missionSystem.skipSequencePhase(); // -> CameraReveal
        const bool camRevealOk = missionSystem.revealCameraActive();
        missionSystem.skipSequencePhase(); // -> MissionCard
        const bool cardNoMarkers = !markerVisibility.worldMarkersVisible();
        missionSystem.skipSequencePhase(); // -> MarkerReveal
        missionSystem.skipSequencePhase(); // -> ActiveStep
        const bool activeStepOk = markerVisibility.worldMarkersVisible() &&
                                  markerVisibility.checkMarkerRule();

        // Complete Step 1 (go_to) & Step 2 (pick_up) at Point A (jadavpur_8b)
        for (int step = 0; step < 2; ++step) {
          const float ptAE = missionSystem.targetEastM();
          const float ptAN = missionSystem.targetNorthM();
          vehicleCtrl.teleportToPose(ptAE, 0.0f, -ptAN, 0.0f);
          for (int s = 0; s < 32; ++s) {
            missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                                 vehicleCtrl.posZ(), 0.0f, 0.06f);
            gameManager.tick(0.06f);
          }
          if (missionSystem.sequencePhase() == MissionSystem::SeqMarkerReveal) {
            missionSystem.skipSequencePhase();
          }
        }
        // Advance CompleteCard -> DUMMY_M02 -> ActiveStep
        if (missionSystem.sequencePhase() == MissionSystem::SeqCompleteCard) {
          missionSystem.skipSequencePhase(); // -> DUMMY_M02 BriefingDialogue
        }
        while (missionSystem.sequencePhase() != MissionSystem::SeqActiveStep &&
               !missionSystem.campaignComplete()) {
          missionSystem.skipSequencePhase();
        }
        const bool reachedB =
            (missionSystem.missionId() == QLatin1String("DUMMY_M02")) &&
            (missionSystem.passengersCount() == 4);

        // Test 0 HP -> GameOver -> Retry from checkpoint
        vehicleCtrl.setHealthAndZones(0.0f, 100.0f, 0.0f, 0.0f, 0.0f);
        gameManager.tick(0.016f);
        const bool gameOverOk = (gameManager.state() == GameManager::GameOver);
        gameManager.restartFromCheckpoint();
        const float minHp = (diff == 2) ? 30.0f : 50.0f;
        const bool respawnOk = (gameManager.state() == GameManager::Playing) &&
                               (vehicleCtrl.health() >= minHp);

        // Quit to menu & Continue loads right state
        gameManager.returnToMainMenu();
        const bool menuNoMarkers = !markerVisibility.worldMarkersVisible();
        const bool contOk =
            gameManager.continueSlot(1) && (gameManager.difficulty() == diff) &&
            (missionSystem.missionId() == QLatin1String("DUMMY_M02")) &&
            (missionSystem.passengersCount() == 4);

        // Move to Point B (jadavpur_station) & dwell 1.6 s -> CompleteCard ->
        // Campaign Complete
        const float ptBE = missionSystem.targetEastM();
        const float ptBN = missionSystem.targetNorthM();
        vehicleCtrl.teleportToPose(ptBE, 0.0f, -ptBN, 0.0f);
        for (int s = 0; s < 32; ++s) {
          missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                               vehicleCtrl.posZ(), 0.0f, 0.06f);
          gameManager.tick(0.06f);
        }
        if (missionSystem.sequencePhase() == MissionSystem::SeqCompleteCard) {
          missionSystem.skipSequencePhase();
        }
        const bool completeOk = missionSystem.campaignComplete() &&
                                !markerVisibility.worldMarkersVisible();

        qInfo().nospace() << "[FrameworkTest] Diff="
                          << gameManager.difficultyLabel()
                          << " | Timer=" << missionSystem.scaledTimeLimitSec()
                          << " (" << timerOk << ")"
                          << " | Warn=" << eventScheduler.warningDurationSec()
                          << "s (" << warnOk << ")"
                          << " | Seq(Prologue=" << prologueNoMarkers
                          << ",Cam=" << camRevealOk << ",Card=" << cardNoMarkers
                          << ",Active=" << activeStepOk << ")"
                          << " | Dlg=" << dlgOk << " | PointA->B=" << reachedB
                          << " | GameOver/Respawn=" << (gameOverOk && respawnOk)
                          << " | Save/Continue=" << (contOk && menuNoMarkers)
                          << " | Complete=" << completeOk;
        allOk = allOk && timerOk && warnOk && prologueNoMarkers &&
                camRevealOk && cardNoMarkers && activeStepOk && dlgOk &&
                reachedB && gameOverOk && respawnOk && contOk &&
                menuNoMarkers && completeOk;
      }

      // VFX, Portal, AlienFleet & Veil acceptance verification
      vfxSystem.clearAll();
      alienFleet.clearAll();
      vfxSystem.spawnExplosion(QVector3D(0.0f, 0.0f, 0.0f), 1.4f);
      const int pid =
          vfxSystem.openPortal(QVector3D(20.0f, 12.0f, -20.0f), 14.0f, 6.0f);
      alienFleet.ensureMothershipVisible();
      alienFleet.spawnCarrierAt(QVector3D(-40.0f, 0.0f, 30.0f));
      alienFleet.spawnDropshipAt(QVector3D(35.0f, 0.0f, 25.0f));
      alienFleet.spawnFighterFlyby(QVector3D(0.0f, 0.0f, 0.0f));
      vfxSystem.spawnBuildingDamage(QVector3D(10.0f, 4.0f, 10.0f), 0.0f, 1.0f);
      vfxSystem.triggerBridgeCollapse(QVector3D(-20.0f, 0.0f, -20.0f), 0.0f);
      vfxSystem.triggerRoadCrack(QVector3D(15.0f, 0.0f, -10.0f), 45.0f, 20.0f);
      vfxSystem.tick(0.016f, QVector3D(0, 10, 40), 0.0f, QVector3D(0, 0, 0));
      alienFleet.tick(0.016f, QVector3D(0, 0, 0));
      const bool vfxOk = (vfxSystem.totalActiveParticles() > 0) &&
                         (vfxSystem.activePortalCount() == 1) &&
                         (alienFleet.activeShipCount() >= 4);

      // Veil bounce + 3s EMP disable test
      vfxSystem.setVeilGameplayEnabled(true);
      vehicleCtrl.teleportToPose(vfxSystem.veilRadius() + 2.0f, 0.0f, 0.0f,
                                 90.0f);
      vfxSystem.tick(0.016f, QVector3D(0, 10, 40), 0.0f,
                     QVector3D(vehicleCtrl.posX(), 0.0f, vehicleCtrl.posZ()));
      const bool veilOk =
          vehicleCtrl.isEmpDisabled() && (vfxSystem.veilEmpRemaining() > 2.5f);
      vfxSystem.closePortal(pid);
      vfxSystem.clearAll();
      alienFleet.clearAll();
      qInfo() << "[VfxFleetTest] Particles/Portals/Ships=" << vfxOk
              << "| VeilBounceEMP=" << veilOk;
      allOk = allOk && vfxOk && veilOk;

      // Railway Station, 3 Trains, 250 Crowd Agents & Derail test
      railwaySystem.spawnTrainNow(0, false);
      railwaySystem.spawnTrainNow(1, false);
      railwaySystem.spawnTrainNow(0, true);
      railwaySystem.tick(0.016f, railwaySystem.stationPlatformSpot());
      const bool railAliveOk = (railwaySystem.activeTrainCount() == 3) &&
                               (railwaySystem.activeAgentCount() == 250);
      railwaySystem.derail(-1);
      railwaySystem.tick(0.016f, railwaySystem.stationPlatformSpot());
      railwaySystem.blockTracks(false);
      qInfo() << "[RailwayTest] Trains(3)=" << railwaySystem.activeTrainCount()
              << "Agents(250)=" << railwaySystem.activeAgentCount()
              << "Ok=" << railAliveOk;
      allOk = allOk && railAliveOk;

      // InvasionDirector Part A verification
      dialogueSystem.clear();
      gameManager.returnToMainMenu();
      invasionDirector.tick(0.016f, QVector3D(0, 10, 0), QVector3D(0, 0, 0),
                            QVector3D(0, 0, -1), 62.0f);
      const bool offInMenu = !invasionDirector.active();
      gameManager.startExploreMap(QStringLiteral("ju_gate_3"));
      invasionDirector.setDebugEnableInExplore(false);
      invasionDirector.tick(0.016f, QVector3D(0, 10, 0), QVector3D(0, 0, 0),
                            QVector3D(0, 0, -1), 62.0f);
      const bool offInExplore = !invasionDirector.active();
      invasionDirector.setDebugEnableInExplore(true);
      invasionDirector.setManualIntensity(4);
      invasionDirector.tick(0.016f, QVector3D(0, 10, 0), QVector3D(200, 0, 200),
                            QVector3D(0, 0, -1), 62.0f);
      invasionDirector.triggerSkyLayer();
      invasionDirector.triggerMidLayer();
      invasionDirector.triggerNearLayer();
      const bool directorActiveOk = invasionDirector.active() &&
                                    (invasionDirector.intensity() == 4) &&
                                    !invasionDirector.nearLayerSuspended();
      invasionDirector.setDebugEnableInExplore(false);
      invasionDirector.setManualIntensity(-1);
      gameManager.returnToMainMenu();
      qInfo() << "[InvasionDirectorTest] OffInMenu=" << offInMenu
              << "OffInExplore=" << offInExplore
              << "ActiveSkyMidNear=" << directorActiveOk;
      allOk = allOk && offInMenu && offInExplore && directorActiveOk;

      // DamageStateSystem Part B test (10, 30, 60, 90, 120 sites)
      damageState.setActLevel(0);
      const int c0 = damageState.activeSiteCount();
      damageState.setActLevel(1);
      const int c1 = damageState.activeSiteCount();
      damageState.setActLevel(2);
      const int c2 = damageState.activeSiteCount();
      damageState.setActLevel(3);
      const int c3 = damageState.activeSiteCount();
      damageState.setActLevel(4);
      const int c4 = damageState.activeSiteCount();
      const bool dmgOk =
          (c0 == 10 && c1 == 30 && c2 == 60 && c3 == 90 && c4 == 120);
      damageState.setActLevel(-1);
      qInfo() << "[DamageStateTest] Sites=" << c0 << c1 << c2 << c3 << c4
              << "| Ok=" << dmgOk;
      allOk = allOk && dmgOk;

      qInfo() << "[FrameworkTest] ALL DIFFICULTIES PASSED:" << allOk;
      QCoreApplication::exit(allOk ? 0 : 1);
    });
    fwTimer->start();
  }

#ifdef ENABLE_RACE_MODE
  if (app.arguments().contains("--test-race-smoke")) {
    QTimer::singleShot(800, [&]() {
      qInfo() << "=== [RaceModeSmokeTest] Starting ===";
      bool ok = true;

      // 1. Pin snapping & Gate 3 rejection
      raceManager.openSetup();
      const bool nearGateRejected =
          !raceManager.selectStartPin(-119.5f, 174.2f);
      const bool southCityOk =
          raceManager.selectPreset(QStringLiteral("south_city"));
      const bool railwayOk =
          raceManager.selectPreset(QStringLiteral("jadavpur_stn"));
      const bool bypassOk =
          raceManager.selectPreset(QStringLiteral("em_bypass"));
      const bool routeOk =
          southCityOk && railwayOk && bypassOk && nearGateRejected &&
          (raceManager.routeManager()->routeDistanceM() > 1000.0f);
      qInfo() << "[RaceTest 1: Routing & Snapping] nearGateRejected="
              << nearGateRejected << "southCity=" << southCityOk
              << "railway=" << railwayOk << "bypass=" << bypassOk
              << "distM=" << raceManager.routeManager()->routeDistanceM();
      ok = ok && routeOk;

      // 2. Start race & countdown -> racing transition
      raceManager.selectPreset(QStringLiteral("south_city"));
      const bool started = raceManager.startRace();
      for (int i = 0; i < 220; ++i)
        raceManager.tick(0.016f); // Advance past 3.2s countdown
      const bool racingStateOk =
          started && (raceManager.state() == race::RaceManager::StateRacing);
      qInfo() << "[RaceTest 2: Start & Countdown] started=" << started
              << "state=" << raceManager.state();
      ok = ok && racingStateOk;

      // 3. Simultaneous P1 & P2 controls + Nitro + Drift physics
      raceManager.input()->applyGamepadInput(0, 1.0f, 0.0f, 0.0f, false, true);
      raceManager.input()->applyGamepadInput(1, 1.0f, 0.0f, 0.0f, false, false);
      for (int i = 0; i < 185; ++i)
        raceManager.tick(0.016f);
      const bool bothMoved = (raceManager.player1()->speedKmh() > 45.0f) &&
                             (raceManager.player2()->speedKmh() > 35.0f) &&
                             raceManager.player1()->nitroActive();
      qInfo() << "[RaceTest 3: Simultaneous Physics] P1="
              << raceManager.player1()->speedKmh()
              << "km/h | P2=" << raceManager.player2()->speedKmh()
              << "km/h | P1Nitro=" << raceManager.player1()->nitroActive()
              << "P1Pos=(" << raceManager.player1()->posX()
              << raceManager.player1()->posZ() << ")";
      ok = ok && bothMoved;

      // 4. Car-to-Car SAT OBB Collision (Head-on & Side-swipe)
      raceManager.player1()->resetAtSpawn(-100.0f, 0.0f, -200.0f, 90.0f);
      raceManager.player2()->resetAtSpawn(-92.0f, 0.0f, -200.0f, -90.0f);
      raceManager.player1()->m_vx = 25.0f;
      raceManager.player2()->m_vx = -25.0f;
      std::vector<race::RaceContactEvent> colContacts;
      std::vector<race::RaceFxBurst> colFx;
      race::PlayerControlState idleIn;
      for (int i = 0; i < 30; ++i) {
        raceManager.physics().stepFrame(
            0.016f, *raceManager.player1(), *raceManager.player2(), idleIn,
            idleIn, *raceManager.config(), raceManager.collisionSystem(),
            &raceManager.surfaceLookup(), true, colContacts, colFx);
      }
      const float sep = std::hypot(
          raceManager.player1()->posX() - raceManager.player2()->posX(),
          raceManager.player1()->posZ() - raceManager.player2()->posZ());
      const bool carColOk = !colContacts.empty() && (sep >= 1.75f);
      qInfo() << "[RaceTest 4: Car-to-Car SAT] contacts=" << colContacts.size()
              << "sepM=" << sep;
      ok = ok && carColOk;

      // 5. Elevation Grounding on Flyover vs Ground
      const float groundH =
          raceManager.collisionSystem().groundHeightAt(-100.0f, -174.0f, 0.0f);
      float flyTestX = -583.0f, flyTestZ = -2398.0f;
      if (!loader.elevationSystem().flyoverChains().empty()) {
        for (const auto &fc : loader.elevationSystem().flyoverChains()) {
          if (!fc.bridgeEdges.empty()) {
            const int be = fc.bridgeEdges[fc.bridgeEdges.size() / 2];
            const auto &pts = loader.mapData().edges()[be].points;
            if (!pts.isEmpty()) {
              const QPointF mid = pts[pts.size() / 2];
              flyTestX = static_cast<float>(mid.x());
              flyTestZ = static_cast<float>(-mid.y());
              break;
            }
          }
        }
      }
      const float flyH = raceManager.collisionSystem().groundHeightAt(
          flyTestX, flyTestZ, 6.5f);
      qInfo() << "[RaceTest 5: Elevation] groundY=" << groundH
              << "flyoverY=" << flyH << "at (" << flyTestX << "," << flyTestZ
              << ")";
      ok = ok && (groundH < 1.0f) && (flyH > 3.0f);

      // 6. Strict Gate 3 Finish Detection (Gate 1 & Gate 2 must NOT win; Gate 3
      // crossing MUST win)
      raceManager.player1()->resetAtSpawn(-44.3f, 0.0f, 114.6f,
                                          -90.0f); // Gate 1
      const bool gate1False = raceManager.routeManager()->checkFinishCrossing(
          *raceManager.player1());
      raceManager.player1()->resetAtSpawn(-116.0f, 0.0f, -174.2f,
                                          -90.0f); // Just outside Gate 3
      raceManager.player1()->m_prevX = -116.0f;
      raceManager.player1()->m_prevZ = -174.2f;
      raceManager.player1()->m_x = -121.5f;
      raceManager.player1()->m_z = -174.2f;
      const bool gate3True = raceManager.routeManager()->checkFinishCrossing(
          *raceManager.player1());
      qInfo() << "[RaceTest 6: Gate 3 Finish] gate1Rejected=" << !gate1False
              << "gate3Triggered=" << gate3True;
      ok = ok && !gate1False && gate3True;

      // 7. Split-screen QML instantiation test + clean exit
      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        QQuickWindow *win = qobject_cast<QQuickWindow *>(roots.first());
        if (win) {
          raceManager.startRace();
          QTimer::singleShot(1200, [&raceManager, win, ok]() {
            QImage img = win->grabWindow();
            img.save("race_splitscreen_capture.png");
            qInfo() << "[RaceTest 7: SplitScreen Render] saved "
                       "race_splitscreen_capture.png size="
                    << img.size();
            raceManager.exitToMainMenu();
            const bool cleanExit = !raceManager.active();
            qInfo() << "=== [RaceModeSmokeTest] CleanExit=" << cleanExit
                    << "ALL PASSED=" << (ok && cleanExit) << " ===";
            QCoreApplication::exit((ok && cleanExit) ? 0 : 1);
          });
          return;
        }
      }
      raceManager.exitToMainMenu();
      QCoreApplication::exit(ok ? 0 : 1);
    });
  }

  if (app.arguments().contains("--test-race-v2")) {
    QTimer::singleShot(800, [&]() {
      qInfo() << "=== [RaceModeV2Suite] Starting Full V2 Verification ===";
      bool ok = true;

      // T1: Baked Map & Environment Props
      const auto *tp = raceManager.trackProvider();
      const bool bakeOk =
          tp && tp->isLoaded() && tp->infills().size() > 5000 &&
          tp->walls().size() > 3000 && tp->deadEnds().size() > 2000 &&
          tp->trees().size() > 8000 && tp->lamps().size() > 10000 &&
          tp->parkedVehicles().size() > 100;
      qInfo() << "[V2-T1 BakedMap] loaded=" << (tp && tp->isLoaded())
              << "infills=" << (tp ? tp->infills().size() : 0)
              << "walls=" << (tp ? tp->walls().size() : 0)
              << "deadEnds=" << (tp ? tp->deadEnds().size() : 0)
              << "trees=" << (tp ? tp->trees().size() : 0)
              << "lamps=" << (tp ? tp->lamps().size() : 0)
              << "parked=" << (tp ? tp->parkedVehicles().size() : 0);
      ok = ok && bakeOk;

      // T2: Physics Calibration (0-60, 0-100, Top Speed, Nitro +30%, Braking
      // 100-0, Reverse)
      {
        race::RaceCollisionSystem emptyCol; // Pure flat road calibration check
        race::RaceVehicle a(0, QStringLiteral("P1"), Qt::red),
            b(1, QStringLiteral("P2"), Qt::blue);
        a.resetAtSpawn(0, 0, 0, 0, 100.0f);
        b.resetAtSpawn(100, 0, 0, 0, 100.0f);
        race::PlayerControlState gas, idle;
        gas.throttle = true;
        std::vector<race::RaceContactEvent> cts;
        std::vector<race::RaceFxBurst> fxs;
        race::RacePhysics phys;

        float t60 = -1.0f, t100 = -1.0f, topNormal = 0.0f;
        for (int step = 1; step <= 26 * 60; ++step) {
          phys.stepFrame(1.0f / 60.0f, a, b, gas, idle, *raceManager.config(),
                         emptyCol, nullptr, true, cts, fxs);
          const float t = step / 60.0f;
          if (t60 < 0.0f && a.speedKmh() >= 60.0f)
            t60 = t;
          if (t100 < 0.0f && a.speedKmh() >= 100.0f)
            t100 = t;
          topNormal = std::max(topNormal, a.speedKmh());
        }

        // Nitro burst test (+30% top speed capability)
        gas.nitro = true;
        float topNitro = topNormal;
        for (int step = 0; step < 6 * 60; ++step) {
          phys.stepFrame(1.0f / 60.0f, a, b, gas, idle, *raceManager.config(),
                         emptyCol, nullptr, true, cts, fxs);
          topNitro = std::max(topNitro, a.speedKmh());
        }

        // 100 -> 0 km/h braking test
        a.resetAtSpawn(0, 0, 0, 0, 0.0f);
        a.m_vz = -(100.0f / 3.6f); // Moving forward (-Z at yaw=0)
        a.m_vx = 0.0f;
        race::PlayerControlState brk;
        brk.brake = true;
        float stopDist = 0.0f;
        for (int step = 0; step < 5 * 60; ++step) {
          phys.stepFrame(1.0f / 60.0f, a, b, brk, idle, *raceManager.config(),
                         emptyCol, nullptr, true, cts, fxs);
          if (a.speedKmh() <= 1.2f || a.isReversing()) {
            stopDist = std::abs(a.posZ());
            break;
          }
        }
        // Continue holding brake -> smooth reverse
        for (int step = 0; step < 3 * 60; ++step) {
          phys.stepFrame(1.0f / 60.0f, a, b, brk, idle, *raceManager.config(),
                         emptyCol, nullptr, true, cts, fxs);
        }
        const bool revOk = a.isReversing() && (a.speedKmh() > 18.0f);
        const bool calOk = (t60 >= 3.6f && t60 <= 5.4f) &&
                           (t100 >= 7.8f && t100 <= 12.2f) &&
                           (topNormal >= 165.0f && topNormal <= 178.0f) &&
                           (topNitro >= 210.0f) &&
                           (stopDist >= 33.0f && stopDist <= 47.0f) && revOk;
        qInfo() << "[V2-T2 PhysicsCal] t60=" << t60 << "s | t100=" << t100
                << "s | top=" << topNormal << "km/h | nitroTop=" << topNitro
                << "km/h | brake100Dist=" << stopDist
                << "m | revSpd=" << a.speedKmh() << "km/h ok=" << calOk;
        ok = ok && calOk;
      }

      // T3: 30 / 60 / 144 FPS Invariance Test
      {
        auto runFixed = [&](float frameDt, int frames) -> float {
          race::RaceCollisionSystem emptyCol;
          race::RaceVehicle v0(0, QStringLiteral("P1"), Qt::red),
              v1(1, QStringLiteral("P2"), Qt::blue);
          v0.resetAtSpawn(0, 0, 0, 0, 0.0f);
          v1.resetAtSpawn(100, 0, 0, 0, 0.0f);
          race::PlayerControlState gas, idle;
          gas.throttle = true;
          std::vector<race::RaceContactEvent> cts;
          std::vector<race::RaceFxBurst> fxs;
          race::RacePhysics phys;
          for (int i = 0; i < frames; ++i) {
            phys.stepFrame(frameDt, v0, v1, gas, idle, *raceManager.config(),
                           emptyCol, nullptr, true, cts, fxs);
          }
          return v0.speedKmh();
        };
        const float spd30 = runFixed(1.0f / 30.0f, 150);
        const float spd60 = runFixed(1.0f / 60.0f, 300);
        const float spd144 = runFixed(1.0f / 144.0f, 720);
        const float spread =
            std::max({spd30, spd60, spd144}) - std::min({spd30, spd60, spd144});
        const bool invOk = (spread < 3.5f);
        qInfo() << "[V2-T3 FpsInvariance] 30fps=" << spd30 << "60fps=" << spd60
                << "144fps=" << spd144 << "spread=" << spread << "ok=" << invOk;
        ok = ok && invOk;
      }

      // T4: Surface Lookup Differentiation
      {
        const auto pAsph =
            race::RaceSurfaceLookup::propsFor(race::RaceSurface::Asphalt);
        const auto pGrass =
            race::RaceSurfaceLookup::propsFor(race::RaceSurface::Grass);
        const auto pWater =
            race::RaceSurfaceLookup::propsFor(race::RaceSurface::Water);
        const bool surfOk = (pAsph.gripMult > pGrass.gripMult) &&
                            (pGrass.gripMult > pWater.gripMult) &&
                            (pWater.dragMult > pAsph.dragMult * 3.0f);
        qInfo() << "[V2-T4 Surfaces] asphGrip=" << pAsph.gripMult
                << "grassGrip=" << pGrass.gripMult
                << "waterGrip=" << pWater.gripMult << "ok=" << surfOk;
        ok = ok && surfOk;
      }

      // T5: Coin Economy, 30c Nitro Buy, 50c EMP (5s / 20s CD), 15c Counter,
      // Zero Carryover & Nav
      {
        raceManager.openSetup();
        raceManager.selectPreset(QStringLiteral("south_city"));
        raceManager.startRace();
        for (int i = 0; i < 200; ++i)
          raceManager.tick(0.016f);

        auto *p1 = raceManager.player1();
        auto *p2 = raceManager.player2();
        const bool initZero = (p1->coins() == 0 && p2->coins() == 0);
        const int spawnedCoins = raceManager.coinManager()->totalCoins();
        const bool navPopulated =
            !p1->turnInstruction().isEmpty() && !p1->turnStageText().isEmpty();

        // Test coin-gated abilities
        p1->m_coins = 0;
        const bool rejectPoorNitro = !raceManager.buyNitroForPlayer(0);
        p1->m_coins = 80;
        p1->m_nitro = 20.0f;
        const bool boughtNitro = raceManager.buyNitroForPlayer(0) &&
                                 (p1->coins() == 50) &&
                                 (std::abs(p1->nitro() - 55.0f) < 0.2f);
        const bool empFired =
            raceManager.triggerEmpForPlayer(0) && (p1->coins() == 0) &&
            (std::abs(p2->empRemainingSec() - 5.0f) < 0.2f) &&
            (std::abs(p1->empAttackCooldownSec() - 20.0f) < 0.2f);
        const bool cdBlocked = !raceManager.triggerEmpForPlayer(0);

        // Verify EMP counter costs 15c, clears victim EMP immediately,
        // preserves attacker's 20s cooldown!
        p2->m_coins = 15;
        const bool countered = raceManager.counterEmpForPlayer(1) &&
                               (p2->coins() == 0) &&
                               (p2->empRemainingSec() == 0.0f) &&
                               (p1->empAttackCooldownSec() > 18.0f);

        // Gate 3 finish: drive physically across Gate 3 pillars and check zero
        // carryover
        p1->m_coins = 45;
        p1->m_y = 0.0f;
        p1->m_yawDeg = -90.0f;
        p1->m_x = -117.0f;
        p1->m_z = -174.2f;
        p1->m_vx = -28.0f;
        p1->m_vz = 0.0f;
        for (int step = 0; step < 20 && raceManager.state() !=
                                            race::RaceManager::StateFinished;
             ++step) {
          raceManager.tick(0.016f);
        }
        const bool finishedClean =
            (raceManager.state() == race::RaceManager::StateFinished) &&
            (p1->coins() == 0) && (p2->coins() == 0);

        const bool econOk = initZero && (spawnedCoins > 20) && navPopulated &&
                            rejectPoorNitro && boughtNitro && empFired &&
                            cdBlocked && countered && finishedClean;
        qInfo() << "[V2-T5 Econ&Nav] coins=" << spawnedCoins
                << "nav=" << p1->turnInstruction() << "buy=" << boughtNitro
                << "emp=" << empFired << "cdBlk=" << cdBlocked
                << "ctr=" << countered << "finZero=" << finishedClean
                << "ok=" << econOk;
        ok = ok && econOk;
      }

      // T6: Live Split-Screen Frame Render Screenshot
      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        QQuickWindow *win = qobject_cast<QQuickWindow *>(roots.first());
        if (win) {
          raceManager.selectPreset(QStringLiteral("south_city"));
          raceManager.startRace();
          for (int i = 0; i < 200; ++i)
            raceManager.tick(0.016f);
          raceManager.player1()->m_coins = 65;
          raceManager.player2()->m_coins = 35;
          raceManager.triggerEmpForPlayer(0);
          QTimer::singleShot(1400, [&raceManager, win, ok]() {
            QImage img = win->grabWindow();
            img.save("race_v2_splitscreen.png");
            qInfo() << "[V2-T6 Render] saved race_v2_splitscreen.png size="
                    << img.size();
            raceManager.exitToMainMenu();
            qInfo() << "=== [RaceModeV2Suite] ALL PASSED=" << ok << " ===";
            QCoreApplication::exit(ok ? 0 : 1);
          });
          return;
        }
      }
      raceManager.exitToMainMenu();
      qInfo() << "=== [RaceModeV2Suite] ALL PASSED=" << ok << " ===";
      QCoreApplication::exit(ok ? 0 : 1);
    });
  }
#endif

  if (app.arguments().contains("--test-story-part1")) {
    QTimer::singleShot(900, [&]() {
      qInfo() << "=== [StoryPart1Suite] Starting On-Foot / NPC / Navigation / "
                 "Task Verification ===";
      bool ok = true;

      // Test A: Intro preservation & Act0 protection vs exit speed restriction
      gameManager.startNewGame(1, GameManager::Normal);
      const bool morningOk = (gameManager.state() == GameManager::Playing) &&
                             (gameManager.openingStage() ==
                              GameManager::StagePeacefulMorningCall1);
      gameManager.replayIntroCinematic(false);
      const bool introPreserved =
          morningOk && (gameManager.state() == GameManager::StoryIntro) &&
          (gameManager.introPhase() == GameManager::IntroSlides);
      gameManager.finishBriefingAndStartPrologue();
      const bool act0LockedExit =
          act0System.active() && !npcTaskSystem.handlePrimaryInteract();
      act0System.finishAct0ToAct1();
      vehicleCtrl.teleportToPose(-138.4f, 0.0f, -174.0f, -158.8f);
      vehicleCtrl.setHealthAndZones(55.0f, 30.0f, 0.0f, 15.0f, 10.0f);

      // Exit blocked above 5 km/h
      vehicleCtrl.setThrottleInput(true);
      for (int i = 0; i < 60; ++i)
        vehicleCtrl.update(0.016f, false);
      const bool highSpdBlocked =
          (vehicleCtrl.speedKmh() > 6.0f) && !playerChar.beginExitCar();
      vehicleCtrl.resetInputs();

      // Stop car and exit beside RHD door
      vehicleCtrl.teleportToPose(-138.4f, 0.0f, -174.0f, -158.8f);
      const bool exitedOk = playerChar.beginExitCar();
      for (int i = 0; i < 80; ++i) {
        playerChar.tick(0.016f);
        npcTaskSystem.tick(0.016f);
      }
      const bool onFootNow =
          exitedOk && playerChar.onFoot() && !vehicleCtrl.driverSeated() &&
          (inputRouter.activeTarget() == QStringLiteral("on-foot"));
      const bool testA =
          introPreserved && act0LockedExit && highSpdBlocked && onFootNow;
      qInfo() << "[Test A: Intro & Car Exit] intro=" << introPreserved
              << "act0Lock=" << act0LockedExit << "spdBlock=" << highSpdBlocked
              << "onFoot=" << onFootNow << "PASS=" << testA;
      ok = ok && testA;

      // Test B: Walk, Sprint, Jump & Collision
      const float startX = playerChar.posX(), startZ = playerChar.posZ();
      playerChar.setForwardInput(true);
      for (int i = 0; i < 60; ++i)
        playerChar.tick(0.016f);
      const float walkDist =
          std::hypot(playerChar.posX() - startX, playerChar.posZ() - startZ);
      const float sx0 = playerChar.posX(), sz0 = playerChar.posZ();
      playerChar.setSprintInput(true);
      for (int i = 0; i < 60; ++i)
        playerChar.tick(0.016f);
      const float sprintDist =
          std::hypot(playerChar.posX() - sx0, playerChar.posZ() - sz0);
      playerChar.setForwardInput(false);
      playerChar.setSprintInput(false);
      const float groundY0 = playerChar.posY();
      playerChar.setJumpInput(true);
      float peakY = groundY0;
      for (int i = 0; i < 45; ++i) {
        playerChar.tick(0.016f);
        peakY = std::max(peakY, playerChar.posY());
      }
      const bool testB = (walkDist > 2.5f) && (sprintDist > walkDist * 1.25f) &&
                         (peakY > groundY0 + 0.35f) && playerChar.onGround();
      qInfo() << "[Test B: Locomotion] walkM=" << walkDist
              << "sprintM=" << sprintDist
              << "jumpPeakDelta=" << (peakY - groundY0) << "PASS=" << testB;
      ok = ok && testB;

      // Test C: Move to RHD door & Re-enter Car
      playerChar.teleportPose(vehicleCtrl.posX() + 1.5f, vehicleCtrl.posY(),
                              vehicleCtrl.posZ() + 0.5f, 0.0f);
      for (int i = 0; i < 5; ++i)
        playerChar.tick(0.016f);
      const bool reEntered = playerChar.beginEnterCar();
      for (int i = 0; i < 80; ++i)
        playerChar.tick(0.016f);
      const bool inCarAgain =
          reEntered && !playerChar.onFoot() && vehicleCtrl.driverSeated() &&
          (inputRouter.activeTarget() == QStringLiteral("car"));
      qInfo() << "[Test C: Car Re-Entry] ok=" << inCarAgain;
      ok = ok && inCarAgain;

      // Test D: NPC Spawning, 4-seat cabin capacity, boarding & alighting
      npcSystem.spawnDefaultStoryCast(vehicleCtrl.posX(), vehicleCtrl.posZ());
      npcSystem.spawnNpc(QStringLiteral("prof_sen"),
                         QStringLiteral("Prof. Sen"), QStringLiteral("Advisor"),
                         vehicleCtrl.posX() + 3.5f, vehicleCtrl.posZ() + 2.0f,
                         QColor(QStringLiteral("#38BDF8")), false, true);
      npcSystem.spawnNpc(QStringLiteral("babu_da"), QStringLiteral("Babu-da"),
                         QStringLiteral("Caretaker"), vehicleCtrl.posX() - 4.0f,
                         vehicleCtrl.posZ() + 3.0f,
                         QColor(QStringLiteral("#A855F7")), false, true);
      const bool b1 = npcSystem.commandBoardVehicle(QStringLiteral("mira"));
      const bool b2 = npcSystem.commandBoardVehicle(QStringLiteral("rohan"));
      const bool b3 = npcSystem.commandBoardVehicle(QStringLiteral("gopal"));
      const bool b4 = npcSystem.commandBoardVehicle(QStringLiteral("prof_sen"));
      const bool b5Rejected =
          !npcSystem.commandBoardVehicle(QStringLiteral("babu_da"));
      for (int i = 0; i < 420; ++i)
        npcSystem.tick(0.016f);
      const int seated4 = npcSystem.passengerCount();
      const int alighted = npcSystem.alightAllPassengers(false);
      for (int i = 0; i < 120; ++i)
        npcSystem.tick(0.016f);
      const bool reboarded =
          npcSystem.commandBoardVehicle(QStringLiteral("mira")) &&
          npcSystem.commandBoardVehicle(QStringLiteral("rohan"));
      for (int i = 0; i < 360; ++i)
        npcSystem.tick(0.016f);
      const bool testD = b1 && b2 && b3 && b4 && b5Rejected && (seated4 == 4) &&
                         (alighted == 4) && reboarded &&
                         (npcSystem.passengerCount() == 2);
      qInfo() << "[Test D: NPC Seats&Board] seated4=" << seated4
              << "reject5th=" << b5Rejected << "alighted=" << alighted
              << "reboard=" << npcSystem.passengerCount() << "PASS=" << testD;
      ok = ok && testD;

      // Test E: Navigation Pathfinding & Elevated Flyover + F15 Debug Overlay
      navSystem.toggleDebugOverlay();
      navSystem.updateDebugVisuals(vehicleCtrl.posX(), vehicleCtrl.posY(),
                                   vehicleCtrl.posZ(), {});
      std::vector<story::NavWaypoint> pathA;
      const bool pathFound =
          navSystem.findPath(QVector3D(-138.0f, 0.0f, -174.0f),
                             QVector3D(-100.0f, 0.0f, -135.0f), pathA);
      float flyX = -583.0f, flyZ = -2398.0f;
      float flyY = 0.0f;
      for (const auto &fc : loader.elevationSystem().flyoverChains()) {
        for (int be : fc.bridgeEdges) {
          const auto &pts = loader.mapData().edges()[be].points;
          if (pts.isEmpty())
            continue;
          const float cx = static_cast<float>(pts[pts.size() / 2].x());
          const float cz = static_cast<float>(-pts[pts.size() / 2].y());
          int layerOut = 0;
          const float hy = navSystem.surfaceHeightAt(cx, cz, 6.5f, &layerOut);
          if (layerOut == 1 && hy > 2.0f) {
            flyX = cx;
            flyZ = cz;
            flyY = hy;
            break;
          }
        }
        if (flyY > 2.0f)
          break;
      }
      const bool flyWalk = navSystem.isWorldWalkable(flyX, flyZ, 1);
      const bool testE = pathFound && !pathA.empty() && (flyY > 2.0f) &&
                         flyWalk && navSystem.debugOverlayVisible() &&
                         (navSystem.debugVertexCount() > 0);
      qInfo() << "[Test E: NavGrid&Flyover] wpts=" << pathA.size()
              << "flyY=" << flyY << "flyWalk=" << flyWalk
              << "dbgVerts=" << navSystem.debugVertexCount()
              << "PASS=" << testE;
      ok = ok && testE;

      // Test F: NPC Specialized Tasks (Mira TreatInjured 6s, Rohan HackPanel
      // 8s, Gopal RepairCar, CarryStretcher)
      playerChar.beginExitCar();
      for (int i = 0; i < 80; ++i)
        playerChar.tick(0.016f);
      npcTaskSystem.relocateTaskNearPlayer(
          QStringLiteral("TASK_TREAT_PATIENT_1"), 4.0f, 0.0f);
      npcTaskSystem.relocateTaskNearPlayer(QStringLiteral("TASK_HACK_PANEL_1"),
                                           6.0f, 3.0f);
      npcTaskSystem.relocateTaskNearPlayer(QStringLiteral("TASK_REPAIR_CAR_1"),
                                           3.0f, -3.0f);
      if (auto *pat = npcSystem.findNpc(QStringLiteral("patient_1"))) {
        pat->pos = QVector3D(playerChar.posX() + 4.0f, playerChar.posY(),
                             playerChar.posZ());
      }
      const bool miraStarted = npcTaskSystem.assignTaskToNpc(
          QStringLiteral("TASK_TREAT_PATIENT_1"), QStringLiteral("mira"));
      const bool rohanStarted = npcTaskSystem.assignTaskToNpc(
          QStringLiteral("TASK_HACK_PANEL_1"), QStringLiteral("rohan"));
      const bool gopalStarted = npcTaskSystem.assignTaskToNpc(
          QStringLiteral("TASK_REPAIR_CAR_1"), QStringLiteral("gopal"));
      for (int i = 0; i < 720; ++i) {
        playerChar.tick(0.016f);
        npcSystem.tick(0.016f);
        npcTaskSystem.tick(0.016f);
      }
      npcTaskSystem.relocateTaskNearPlayer(
          QStringLiteral("TASK_CARRY_STRETCHER_1"), 5.0f, -2.0f);
      const bool stretcherStarted = npcTaskSystem.assignTaskToNpc(
          QStringLiteral("TASK_CARRY_STRETCHER_1"));
      for (int i = 0; i < 550; ++i) {
        playerChar.tick(0.016f);
        npcSystem.tick(0.016f);
        npcTaskSystem.tick(0.016f);
      }
      const bool miraDone =
          (npcTaskSystem.getTaskState(QStringLiteral("TASK_TREAT_PATIENT_1")) ==
           NpcTaskSystem::TaskCompleted);
      const bool rohanDone =
          (npcTaskSystem.getTaskState(QStringLiteral("TASK_HACK_PANEL_1")) ==
           NpcTaskSystem::TaskCompleted);
      const bool gopalDone =
          (npcTaskSystem.getTaskState(QStringLiteral("TASK_REPAIR_CAR_1")) ==
           NpcTaskSystem::TaskCompleted) &&
          (vehicleCtrl.health() > 75.0f);
      const bool stretcherDone =
          (npcTaskSystem.getTaskState(QStringLiteral(
               "TASK_CARRY_STRETCHER_1")) == NpcTaskSystem::TaskCompleted);
      const bool testF = miraStarted && rohanStarted && gopalStarted &&
                         stretcherStarted && miraDone && rohanDone &&
                         gopalDone && stretcherDone;
      qInfo() << "[Test F: NPC Tasks] mira=" << miraDone
              << "rohan=" << rohanDone << "gopalRep=" << gopalDone
              << "vehHp=" << vehicleCtrl.health()
              << "stretcher=" << stretcherDone << "PASS=" << testF;
      ok = ok && testF;

      // Test G & H: Context prompt & Save/Load roundtrip
      const bool saved = gameManager.saveCurrentSlot();
      const float savedPx = playerChar.posX();
      const int savedCompleted = npcTaskSystem.completedTaskCount();
      playerChar.teleportPose(0.0f, 0.0f, 0.0f, 0.0f);
      const bool loaded = gameManager.continueSlot(gameManager.activeSlot());
      const bool testH =
          saved && loaded && (std::abs(playerChar.posX() - savedPx) < 0.25f) &&
          (npcTaskSystem.completedTaskCount() == savedCompleted) &&
          playerChar.onFoot();
      qInfo() << "[Test G/H: Context&SaveLoad] completed=" << savedCompleted
              << "restoredOnFoot=" << playerChar.onFoot() << "PASS=" << testH;
      ok = ok && testH;

      // Test I: Performance (CPU update step cost) + Visual Capture
      QElapsedTimer timer;
      timer.start();
      for (int f = 0; f < 240; ++f) {
        playerChar.tick(0.016f);
        npcSystem.tick(0.016f);
        npcTaskSystem.tick(0.016f);
        navSystem.updateDebugVisuals(playerChar.posX(), playerChar.posY(),
                                     playerChar.posZ(),
                                     npcSystem.collectNavDebugRecords());
      }
      const double avgTickMs =
          static_cast<double>(timer.nsecsElapsed()) / (240.0 * 1.0e6);
      qInfo() << "[Test I: CPU StepPerf] avgCombinedTickMs="
              << QString::number(avgTickMs, 'f', 3)
              << "ms (budget < 4.0 ms for 60 FPS)";
      ok = ok && (avgTickMs < 4.0);

      // Visual screenshot with seated passengers inside open cabin + Ramesh on
      // foot + F15 debug overlay
      npcSystem.commandBoardVehicle(QStringLiteral("mira"));
      npcSystem.commandBoardVehicle(QStringLiteral("gopal"));
      for (int f = 0; f < 160; ++f) {
        playerChar.tick(0.016f);
        npcSystem.tick(0.016f);
        npcTaskSystem.tick(0.016f);
      }
      navSystem.updateDebugVisuals(playerChar.posX(), playerChar.posY(),
                                   playerChar.posZ(),
                                   npcSystem.collectNavDebugRecords());
      vehicleCtrl.setDoors(45.0f, 45.0f);

      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        if (QQuickWindow *win = qobject_cast<QQuickWindow *>(roots.first())) {
          QTimer::singleShot(1400, [&gameManager, win, ok]() {
            QImage img = win->grabWindow();
            img.save("story_part1_verification.png");
            qInfo() << "[Test Visual] saved story_part1_verification.png size="
                    << img.size();
            gameManager.returnToMainMenu();
            qInfo() << "=== [StoryPart1Suite] ALL PASSED=" << ok << " ===";
            QCoreApplication::exit(ok ? 0 : 1);
          });
          return;
        }
      }
      qInfo() << "=== [StoryPart1Suite] ALL PASSED=" << ok << " ===";
      QCoreApplication::exit(ok ? 0 : 1);
    });
  }

  if (app.arguments().contains("--test-story-part2")) {
    QTimer::singleShot(900, [&]() {
      qInfo() << "=== [StoryPart2Suite] Starting Revised Opening, Evacuation, "
                 "Winch & M01 Verification ===";
      bool ok = true;

      // TEST A: First Call & Peaceful 08:12 AM Morning
      gameManager.startNewGame(1, GameManager::Normal);
      trafficSystem.tick(0.05f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                         vehicleCtrl.posZ(), true);
      for (int i = 0; i < 30; ++i) {
        trafficSystem.tick(0.05f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), true);
      }
      invasionDirector.tick(
          0.05f, QVector3D(vehicleCtrl.posX(), 2.4f, vehicleCtrl.posZ()),
          QVector3D(vehicleCtrl.posX(), 0.0f, vehicleCtrl.posZ()),
          QVector3D(0, 0, -1), 60.0f);
      const int initialPedCount = trafficSystem.pedestrianCount();
      const int initialVehCount = trafficSystem.vehicleCount();
      const bool testA =
          (gameManager.openingStage() ==
           GameManager::StagePeacefulMorningCall1) &&
          gameManager.timeBadgeText().contains(QStringLiteral("08:12 AM")) &&
          !gameManager.attackStarted() && !invasionDirector.active() &&
          (damageState.activeSiteCount() == 0) &&
          (trafficSystem.emergencyState() == TrafficSystem::EmergencyNormal) &&
          (initialVehCount > 0) && (initialPedCount > 0) &&
          (dialogueSystem.currentDialogueId() ==
           QStringLiteral("DLG_PHASE_A_CALL1"));
      qInfo() << "[Test A: 08:12 AM & 1st Call] stage="
              << gameManager.openingStage()
              << "badge=" << gameManager.timeBadgeText()
              << "veh=" << initialVehCount << "ped=" << initialPedCount
              << "dlg=" << dialogueSystem.currentDialogueId()
              << "PASS=" << testA;
      ok = ok && testA;

      // Advance Phase A dialogue naturally via tick() -> should trigger Phase B
      // Sky Fracture
      for (int i = 0; i < 240 && gameManager.openingStage() ==
                                     GameManager::StagePeacefulMorningCall1;
           ++i) {
        gameManager.tick(0.06f);
      }

      // TEST B: Reused Sky Fracture Animation (IncidentPlayer)
      const bool testB =
          (gameManager.openingStage() == GameManager::StageSkyFracture) &&
          (gameManager.state() == GameManager::StoryIntro) &&
          (incidentPlayer.mode() == IncidentPlayer::ModePlayingBaked ||
           incidentPlayer.mode() == IncidentPlayer::ModePlayingLive ||
           gameManager.introPhase() == GameManager::IntroBaking);
      qInfo() << "[Test B: Reused Sky Fracture] stage="
              << gameManager.openingStage() << "state=" << gameManager.state()
              << "incMode=" << incidentPlayer.mode()
              << "incDur=" << incidentPlayer.duration() << "PASS=" << testB;
      ok = ok && testB;

      // Complete Sky Fracture -> transitions to Phase C 2nd Call + Emergency
      // State
      incidentPlayer.stop();
      gameManager.onSkyFractureFinished();

      // TEST C: Second Call (Ranikuthi), Static Interference & Cellular Network
      // Unavailable
      const bool startedCall2 =
          (gameManager.openingStage() == GameManager::StageEmergencyCall2) &&
          gameManager.attackStarted() &&
          (dialogueSystem.currentDialogueId() ==
           QStringLiteral("DLG_PHASE_C_CALL2"));
      for (int i = 0; i < 260 && gameManager.openingStage() ==
                                     GameManager::StageEmergencyCall2;
           ++i) {
        gameManager.tick(0.06f);
      }
      const bool testC =
          startedCall2 && gameManager.cellNetworkUnavailable() &&
          gameManager.phoneCallsDisabled() && !gameManager.phoneCallActive() &&
          (gameManager.openingStage() == GameManager::StageM01Active) &&
          (missionSystem.missionId() == QStringLiteral("M01_RESCUE_SEN"));
      qInfo() << "[Test C: 2nd Call & Cell Outage] call2=" << startedCall2
              << "cellDown=" << gameManager.cellNetworkUnavailable()
              << "mission=" << missionSystem.missionId() << "PASS=" << testC;
      ok = ok && testC;

      // TEST D & E: City-Wide Evacuation (Pedestrians Shelter, Traffic
      // Brakes/Stops, No Normal Spawns)
      for (int i = 0; i < 160; ++i) {
        trafficSystem.tick(0.05f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), true);
      }
      const bool testD =
          (trafficSystem.emergencyState() == TrafficSystem::CityUnderAttack) &&
          (trafficSystem.shelteredPedestrians() > 0) &&
          (trafficSystem.pedestrianCount() < initialPedCount);
      const bool testE = (trafficSystem.activeMovingVehicles() == 0) &&
                         (trafficSystem.stoppedEmergencyVehicles() > 0);
      qInfo() << "[Test D: Ped Evacuation] initPeds=" << initialPedCount
              << "nowPeds=" << trafficSystem.pedestrianCount()
              << "sheltered=" << trafficSystem.shelteredPedestrians()
              << "PASS=" << testD;
      qInfo() << "[Test E: Traffic Evacuation] movingVeh="
              << trafficSystem.activeMovingVehicles()
              << "stoppedEmerg=" << trafficSystem.stoppedEmergencyVehicles()
              << "PASS=" << testE;
      ok = ok && testD && testE;

      // TEST F: Road Obstructions + Physical Blocking + Detour Graph
      // Connectivity
      const int initBlkObs = roadObstacles.activeBlockingCount();
      const int initBlkEdges = roadObstacles.blockedEdgeCount();
      const float routedWithObs = missionSystem.routedDistM();
      // Drive car right into Fallen Tree at Bijoygarh (-655.5, 476.1) to verify
      // collision stops it
      vehicleCtrl.teleportToPose(-658.2f, 0.0f, 466.0f, 159.7f);
      vehicleCtrl.setThrottleInput(true);
      for (int i = 0; i < 80; ++i) {
        vehicleCtrl.update(0.016f, false);
        roadObstacles.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), vehicleCtrl.yawDeg(),
                           vehicleCtrl.speedKmh(), true);
      }
      vehicleCtrl.resetInputs();
      const float distFromTreeAfterHit = std::hypot(
          vehicleCtrl.posX() - (-655.5f), vehicleCtrl.posZ() - 476.1f);
      const bool blockedPhysically =
          (distFromTreeAfterHit > 1.5f) && (vehicleCtrl.posZ() < 476.1f);
      const bool testF = (initBlkObs >= 5) && (initBlkEdges >= 6) &&
                         (routedWithObs > 1500.0f) && blockedPhysically;
      qInfo() << "[Test F: Road Obstacles] active=" << initBlkObs
              << "edges=" << initBlkEdges << "routedM=" << routedWithObs
              << "distFromTree=" << distFromTreeAfterHit << "PASS=" << testF;
      ok = ok && testF;

      // TEST G: In-Car Winch Clearing Without Exiting Car
      vehicleCtrl.teleportToPose(-658.0f, 0.0f, 468.5f, 159.7f);
      roadObstacles.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                         vehicleCtrl.posZ(), vehicleCtrl.yawDeg(), 0.0f, true);
      const bool nearTreeReady =
          roadObstacles.hasNearbyClearable() && !playerChar.onFoot() &&
          roadObstacles.promptText().contains(QStringLiteral("HOLD E"));
      roadObstacles.setClearingHeld(true);
      bool sawWinchCable = false;
      for (int i = 0; i < 240; ++i) {
        roadObstacles.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), vehicleCtrl.yawDeg(), 0.0f,
                           true);
        if (roadObstacles.winchActive() &&
            roadObstacles.winchLengthM() > 1.0f) {
          sawWinchCable = true;
        }
        if (roadObstacles.clearedCount() >= 1)
          break;
      }
      roadObstacles.setClearingHeld(false);
      const bool testG = nearTreeReady && sawWinchCable &&
                         !playerChar.onFoot() &&
                         (roadObstacles.clearedCount() == 1) &&
                         (roadObstacles.blockedEdgeCount() < initBlkEdges);
      qInfo() << "[Test G: In-Car Winch Clear] ready=" << nearTreeReady
              << "winch=" << sawWinchCable
              << "stillInCar=" << !playerChar.onFoot()
              << "cleared=" << roadObstacles.clearedCount()
              << "edgesNow=" << roadObstacles.blockedEdgeCount()
              << "PASS=" << testG;
      ok = ok && testG;

      // TEST H: Rescue Timer Expiry Failure & Checkpoint Retry
      const float normalTimer = missionSystem.scaledTimeLimitSec();
      missionSystem.setDifficulty(0); // Easy
      gameManager.beginM01RescueMission();
      const float easyTimer = missionSystem.scaledTimeLimitSec();
      missionSystem.setDifficulty(2); // Hard
      gameManager.beginM01RescueMission();
      const float hardTimer = missionSystem.scaledTimeLimitSec();
      missionSystem.setDifficulty(1); // Back to Normal
      gameManager.beginM01RescueMission();
      // Drain timer past limit to test failure + checkpoint restart
      for (int i = 0; i < 62; ++i) {
        missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                             vehicleCtrl.posZ(), 0.0f, 5.0f);
        if (gameManager.state() == GameManager::GameOver)
          break;
      }
      const bool expiredFailed = (gameManager.state() == GameManager::GameOver);
      gameManager.restartFromCheckpoint();
      const bool retryRestored =
          (gameManager.state() == GameManager::Playing) &&
          (missionSystem.timeRemainingSec() > 250.0f) &&
          (roadObstacles.clearedCount() == 0);
      const bool testH = (easyTimer > normalTimer) &&
                         (normalTimer > hardTimer) && expiredFailed &&
                         retryRestored;
      qInfo() << "[Test H: Timer&Retry] easy=" << easyTimer
              << "norm=" << normalTimer << "hard=" << hardTimer
              << "expired=" << expiredFailed << "restored=" << retryRestored
              << "PASS=" << testH;
      ok = ok && testH;

      // TEST I: Drive/Arrive at Ranikuthi -> Contact Prof. Sen [E] -> Board
      // Seat -> Step 3 Active
      vehicleCtrl.teleportToPose(-1917.6f, 0.0f, 1635.1f, -62.6f);
      for (int i = 0; i < 40; ++i) {
        missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                             vehicleCtrl.posZ(), 0.0f, 0.05f);
      }
      const bool step2Interact =
          (missionSystem.currentStepId() == QStringLiteral("M01_S2")) &&
          (missionSystem.currentStepType() == QStringLiteral("interact_npc"));
      npcTaskSystem.tick(0.05f);
      const bool promptContact = npcTaskSystem.contextPrompt().contains(
          QStringLiteral("PROFESSOR SEN"));
      const bool contacted = npcTaskSystem.handlePrimaryInteract();
      for (int i = 0; i < 220; ++i) {
        npcSystem.tick(0.016f);
        npcTaskSystem.tick(0.016f);
      }
      const auto *senEnt = npcSystem.findNpc(QStringLiteral("prof_sen"));
      const bool testI =
          step2Interact && promptContact && contacted && senEnt &&
          (senEnt->state == NpcSystem::Seated) &&
          (npcSystem.passengerCount() == 1) &&
          (missionSystem.currentStepId() == QStringLiteral("M01_S3"));
      qInfo() << "[Test I: Ranikuthi Contact&Board] s2=" << step2Interact
              << "prompt=" << promptContact
              << "boarded=" << (senEnt ? senEnt->state : -1)
              << "pax=" << npcSystem.passengerCount()
              << "step=" << missionSystem.currentStepId() << "PASS=" << testI;
      ok = ok && testI;

      // TEST J: Prajukti Bhavan Signal Processing Lab Arrival & Scope Stop
      vehicleCtrl.teleportToPose(26.0f, 0.0f, -48.0f, 82.0f);
      for (int i = 0; i < 50; ++i) {
        missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                             vehicleCtrl.posZ(), 0.0f, 0.05f);
        gameManager.tick(0.05f);
        npcSystem.tick(0.05f);
      }
      const bool arrivedLab =
          (gameManager.openingStage() == GameManager::StageM01LabArrival) &&
          gameManager.showLabBenchReadout() &&
          (dialogueSystem.currentDialogueId() ==
           QStringLiteral("DLG_M01_LAB_ARRIVAL"));
      for (int i = 0; i < 320 && gameManager.openingStage() ==
                                     GameManager::StageM01LabArrival;
           ++i) {
        gameManager.tick(0.05f);
        npcSystem.tick(0.05f);
      }
      const bool completedStop =
          (gameManager.openingStage() == GameManager::StageM01Complete) &&
          (missionSystem.missionId() == QStringLiteral("M01_RESCUE_SEN")) &&
          (missionSystem.missionCount() >= 2);
      const bool testJ = arrivedLab && completedStop;
      qInfo() << "[Test J: Prajukti Lab & Stop] arrived=" << arrivedLab
              << "complete="
              << (gameManager.openingStage() == GameManager::StageM01Complete)
              << "missions=" << missionSystem.missionCount()
              << "PASS=" << testJ;
      ok = ok && testJ;

      // TEST K: Mode Preservation (ExploreMap) & Performance Budget (< 4 ms CPU
      // tick)
      gameManager.startExploreMap(QStringLiteral("ju_gate"));
      const bool exploreClean =
          (gameManager.state() == GameManager::ExploreMap) &&
          (trafficSystem.emergencyState() == TrafficSystem::EmergencyNormal) &&
          (gameManager.openingStage() == GameManager::StageNone);
      QElapsedTimer perf;
      perf.start();
      for (int f = 0; f < 240; ++f) {
        vehicleCtrl.update(0.016f, false);
        trafficSystem.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), true);
        roadObstacles.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), vehicleCtrl.yawDeg(),
                           vehicleCtrl.speedKmh(), true);
        missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                             vehicleCtrl.posZ(), vehicleCtrl.speedKmh(),
                             0.016f);
        invasionDirector.tick(
            0.016f, QVector3D(vehicleCtrl.posX(), 3.0f, vehicleCtrl.posZ()),
            QVector3D(vehicleCtrl.posX(), 0.0f, vehicleCtrl.posZ()),
            QVector3D(0, 0, -1), 60.0f);
      }
      const double avgTickMs =
          static_cast<double>(perf.nsecsElapsed()) / (240.0 * 1.0e6);
      const bool testK = exploreClean && (avgTickMs < 4.0);
      qInfo() << "[Test K: Explore&Perf] exploreClean=" << exploreClean
              << "avgTickMs=" << QString::number(avgTickMs, 'f', 3)
              << "ms PASS=" << testK;
      ok = ok && testK;

      // Re-enter live M01 scene looking at Bijoygarh Fallen Tree + Active Winch
      // Cable for Visual Screenshot!
      gameManager.startNewGame(1, GameManager::Normal);
      gameManager.skipPhoneCallAndAdvance();
      incidentPlayer.stop();
      gameManager.onSkyFractureFinished();
      gameManager.skipPhoneCallAndAdvance();
      vehicleCtrl.teleportToPose(-658.0f, 0.0f, 468.5f, 159.7f);
      roadObstacles.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                         vehicleCtrl.posZ(), vehicleCtrl.yawDeg(), 0.0f, true);
      roadObstacles.setClearingHeld(true);
      for (int f = 0; f < 55; ++f) {
        roadObstacles.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), vehicleCtrl.yawDeg(), 0.0f,
                           true);
        vehicleCtrl.update(0.016f, false);
        trafficSystem.tick(0.016f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), true);
      }

      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        if (QQuickWindow *win = qobject_cast<QQuickWindow *>(roots.first())) {
          QTimer::singleShot(1400, [&gameManager, &roadObstacles, win, ok]() {
            QImage img = win->grabWindow();
            img.save("story_part2_verification.png");
            qInfo() << "[Test Visual] saved story_part2_verification.png size="
                    << img.size();
            roadObstacles.setClearingHeld(false);
            gameManager.returnToMainMenu();
            qInfo() << "=== [StoryPart2Suite] ALL PASSED=" << ok << " ===";
            QCoreApplication::exit(ok ? 0 : 1);
          });
          return;
        }
      }
      qInfo() << "=== [StoryPart2Suite] ALL PASSED=" << ok << " ===";
      QCoreApplication::exit(ok ? 0 : 1);
    });
  }

  if (app.arguments().contains(QStringLiteral("--test-story-part3"))) {
    QTimer::singleShot(1200, [&]() {
      qInfo()
          << "=== [StoryPart3Suite] M02: THE LAST LOCAL FULL VERIFICATION ===";
      bool ok = true;

      // TEST 3A: M01 Complete -> M02 Lab Discovery (no opening/sky-fracture
      // replay, cell remains dead)
      gameManager.startNewGame(2, GameManager::Normal);
      gameManager.skipPhoneCallAndAdvance();
      incidentPlayer.stop();
      gameManager.onSkyFractureFinished();
      gameManager.skipPhoneCallAndAdvance(); // M01 active
      vehicleCtrl.teleportToPose(26.0f, 0.0f, -48.0f, 82.0f);
      for (int i = 0; i < 60; ++i) {
        missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                             vehicleCtrl.posZ(), 0.0f, 0.05f);
        gameManager.tick(0.05f);
        npcSystem.tick(0.05f);
      }
      gameManager.advanceM01ToM02();
      const bool labDiscOk =
          (gameManager.openingStage() == GameManager::StageM02LabDiscovery) &&
          gameManager.m01Complete() && gameManager.cellNetworkUnavailable() &&
          gameManager.phoneCallsDisabled() &&
          !gameManager.kaelVorBroadcastActive() &&
          (missionSystem.missionId() == QStringLiteral("M02_THE_LAST_LOCAL")) &&
          (missionSystem.currentStepId() == QStringLiteral("M02_S1")) &&
          (dialogueSystem.currentDialogueId() ==
           QStringLiteral("DLG_M02_LAB_DISCOVERY"));
      for (int i = 0; i < 600 && gameManager.openingStage() ==
                                     GameManager::StageM02LabDiscovery;
           ++i) {
        gameManager.tick(0.05f);
      }
      const bool phaseAOk =
          (gameManager.openingStage() == GameManager::StageM02PhaseADrive) &&
          (missionSystem.routedDistM() > 50.0f &&
           missionSystem.routedDistM() < 5000.0f);
      const bool test3A = labDiscOk && phaseAOk;
      qInfo() << "[Test 3A: M01->M02 Lab Discovery & Route] labDisc="
              << labDiscOk << "phaseA=" << phaseAOk
              << "routedDistM=" << missionSystem.routedDistM()
              << "PASS=" << test3A;
      ok = ok && test3A;

      // TEST 3B: Phase A Approach Obstacle Winch Clear & Arrival at Jadavpur
      // Station
      vehicleCtrl.teleportToPose(120.1f, 0.0f, 69.4f, 90.0f);
      for (int f = 0; f < 10; ++f) {
        roadObstacles.tick(0.05f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), vehicleCtrl.yawDeg(), 0.0f,
                           true);
      }
      const bool approachNear = !roadObstacles.nearbyObstacleId().isEmpty();
      roadObstacles.setClearingHeld(true);
      for (int f = 0; f < 85; ++f) {
        roadObstacles.tick(0.05f, vehicleCtrl.posX(), vehicleCtrl.posY(),
                           vehicleCtrl.posZ(), vehicleCtrl.yawDeg(), 0.0f,
                           true);
      }
      roadObstacles.setClearingHeld(false);
      const bool approachCleared =
          !roadObstacles.blockedEdges().contains(131) &&
          !roadObstacles.blockedEdges().contains(158);

      vehicleCtrl.teleportToPose(missionSystem.targetEastM(), 0.0f,
                                 -missionSystem.targetNorthM(), 90.0f);
      for (int i = 0; i < 60; ++i) {
        missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                             vehicleCtrl.posZ(), 0.0f, 0.05f);
        gameManager.tick(0.05f);
        npcSystem.tick(0.05f);
      }
      const bool arrivedStation =
          (gameManager.openingStage() == GameManager::StageM02PhaseBRescue) &&
          railwaySystem.tracksBlocked() &&
          (railwaySystem.stationDamageLevel() > 0.1f) &&
          (missionSystem.currentStepId() == QStringLiteral("M02_S2")) &&
          (npcSystem.findNpc(QStringLiteral("st_injured")) != nullptr) &&
          (npcSystem.findNpc(QStringLiteral("st_pax_1")) != nullptr) &&
          (npcSystem.findNpc(QStringLiteral("st_pax_2")) != nullptr) &&
          (npcSystem.findNpc(QStringLiteral("st_pax_3")) != nullptr);
      const bool test3B = approachNear && approachCleared && arrivedStation;
      qInfo() << "[Test 3B: Phase A Winch & Station Arrival] near="
              << approachNear << "cleared=" << approachCleared
              << "arrived=" << arrivedStation
              << "tracksBlocked=" << railwaySystem.tracksBlocked()
              << "PASS=" << test3B;
      ok = ok && test3B;

      // TEST 3C: Phase B Station Disaster Rescue (Jammed Gate, Mira 6s Treat,
      // Train Evac)
      const QVector3D gatePos = gameManager.jammedGatePos();
      playerChar.beginExitCar();
      for (int i = 0; i < 40; ++i)
        playerChar.tick(0.05f);
      playerChar.teleportPose(gatePos.x(), gatePos.y(), gatePos.z() + 1.0f,
                              0.0f);
      for (int i = 0; i < 10; ++i) {
        npcTaskSystem.tick(0.05f);
        npcSystem.tick(0.05f);
      }
      const bool gateStarted = npcTaskSystem.activateTaskByPlayer(
          QStringLiteral("TASK_M02_OPEN_GATE"));
      for (int i = 0; i < 90; ++i) {
        npcTaskSystem.tick(0.05f);
        npcSystem.tick(0.05f);
        gameManager.tick(0.05f);
      }
      const bool gateOpened =
          gameManager.jammedGateOpen() &&
          (npcTaskSystem.getTaskState(QStringLiteral("TASK_M02_OPEN_GATE")) ==
           NpcTaskSystem::TaskCompleted);

      const bool treatStarted = npcTaskSystem.activateTaskByPlayer(
          QStringLiteral("TASK_M02_TREAT_INJURED"));
      for (int i = 0; i < 400 &&
                      npcTaskSystem.getTaskState(QStringLiteral(
                          "TASK_M02_TREAT_INJURED")) == NpcTaskSystem::TaskAssigned;
           ++i) {
        npcTaskSystem.tick(0.05f);
        npcSystem.tick(0.05f);
        gameManager.tick(0.05f);
      }
      for (int i = 0; i < 40; ++i) { // ~2.0s into 6.0s treatment: Mira still treating
        npcTaskSystem.tick(0.05f);
        npcSystem.tick(0.05f);
        gameManager.tick(0.05f);
      }
      const bool treatInProgress =
          (npcTaskSystem.getTaskState(QStringLiteral(
               "TASK_M02_TREAT_INJURED")) == NpcTaskSystem::TaskInProgress);
      for (int i = 0; i < 180 &&
                      npcTaskSystem.getTaskState(QStringLiteral(
                          "TASK_M02_TREAT_INJURED")) != NpcTaskSystem::TaskCompleted;
           ++i) {
        npcTaskSystem.tick(0.05f);
        npcSystem.tick(0.05f);
        gameManager.tick(0.05f);
      }
      const auto *injNpc = npcSystem.findNpc(QStringLiteral("st_injured"));
      const bool treatDone =
          (npcTaskSystem.getTaskState(QStringLiteral(
               "TASK_M02_TREAT_INJURED")) == NpcTaskSystem::TaskCompleted) &&
          injNpc && !injNpc->isInjured && injNpc->eligibleForBoarding;

      const bool evacStarted = npcTaskSystem.activateTaskByPlayer(
          QStringLiteral("TASK_M02_EVAC_TRAIN"));
      for (int i = 0; i < 100; ++i) {
        npcTaskSystem.tick(0.05f);
        npcSystem.tick(0.05f);
        gameManager.tick(0.05f);
      }
      const bool evacDone =
          (npcTaskSystem.getTaskState(QStringLiteral("TASK_M02_EVAC_TRAIN")) ==
           NpcTaskSystem::TaskCompleted) &&
          (gameManager.openingStage() == GameManager::StageM02PhaseCSignal) &&
          (missionSystem.currentStepId() == QStringLiteral("M02_S3"));
      const bool test3C = gateStarted && gateOpened && treatStarted &&
                          treatInProgress && treatDone && evacStarted &&
                          evacDone;
      qInfo() << "[Test 3C: Phase B Station Rescue] gateOpen=" << gateOpened
              << "treatMidProg=" << treatInProgress << "treatDone=" << treatDone
              << "evacDone=" << evacDone
              << "stage=" << gameManager.openingStage() << "PASS=" << test3C;
      ok = ok && test3C;

      // TEST 3D: Phase C Hold-E Signal Download (8s, cancel-on-early-release &
      // non-repeatable guard)
      const QVector3D consolePos = gameManager.signalConsolePos();
      playerChar.teleportPose(consolePos.x(), consolePos.y(),
                              consolePos.z() + 1.0f, 180.0f);
      for (int i = 0; i < 10; ++i)
        npcTaskSystem.tick(0.05f);
      const bool nearPromptOk = npcTaskSystem.nearSignalConsole() &&
                                npcTaskSystem.holdDownloadPromptVisible();

      npcTaskSystem.setSignalDownloadHeld(true);
      for (int i = 0; i < 50; ++i)
        npcTaskSystem.tick(0.05f); // 2.5s partial
      npcTaskSystem.setSignalDownloadHeld(false);
      for (int i = 0; i < 10; ++i)
        npcTaskSystem.tick(0.05f);
      const bool earlyCancelOk = !npcTaskSystem.signalRecordingRecovered();

      npcTaskSystem.setSignalDownloadHeld(true);
      for (int i = 0; i < 170; ++i) { // 8.5s full hold
        npcTaskSystem.tick(0.05f);
        gameManager.tick(0.05f);
      }
      npcTaskSystem.setSignalDownloadHeld(false);
      const bool downloadedOk = npcTaskSystem.signalRecordingRecovered() &&
                                gameManager.signalRecordingRecovered() &&
                                !npcTaskSystem.holdDownloadPromptVisible();
      const bool test3D = nearPromptOk && earlyCancelOk && downloadedOk;
      qInfo() << "[Test 3D: Signal Hold-E Download] near=" << nearPromptOk
              << "earlyCancel=" << earlyCancelOk
              << "downloaded=" << downloadedOk << "PASS=" << test3D;
      ok = ok && test3D;

      // TEST 3E: Kael-Vor First Broadcast Cutscene & ~60m Sky Hologram
      const bool holoActive = (gameManager.openingStage() ==
                               GameManager::StageM02KaelVorBroadcast) &&
                              gameManager.kaelVorBroadcastActive() &&
                              (gameManager.state() == GameManager::Cutscene) &&
                              cutsceneSystem.active() &&
                              (dialogueSystem.currentDialogueId() ==
                               QStringLiteral("DLG_KAELVOR_BROADCAST")) &&
                              (gameManager.kaelVorHologramPos().y() > 10.0f);
      // Tick partway into cutscene so camera frames station + 60m hologram
      // cleanly, then capture screenshot!
      for (int i = 0; i < 90; ++i) {
        gameManager.tick(0.05f);
      }
      QList<QObject *> roots = engine.rootObjects();
      if (!roots.isEmpty()) {
        if (QQuickWindow *win = qobject_cast<QQuickWindow *>(roots.first())) {
          win->requestUpdate();
          for (int p = 0; p < 6; ++p)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 40);
          QImage holoImg = win->grabWindow();
          holoImg.save(QStringLiteral("story_part3_kaelvor_hologram.png"));
          qInfo()
              << "[Test 3E Visual] saved story_part3_kaelvor_hologram.png size="
              << holoImg.size();
        }
      }
      for (int i = 0; i < 240 && gameManager.openingStage() ==
                                     GameManager::StageM02KaelVorBroadcast;
           ++i) {
        gameManager.tick(0.05f);
      }
      const bool postBroadcastEscape =
          (gameManager.openingStage() == GameManager::StageM02EscapeDrive) &&
          (gameManager.state() == GameManager::Playing) &&
          (missionSystem.currentStepId() == QStringLiteral("M02_S4"));
      const bool test3E = holoActive && postBroadcastEscape;
      qInfo() << "[Test 3E: Kael-Vor Broadcast Hologram] holo=" << holoActive
              << "escapeStarted=" << postBroadcastEscape << "PASS=" << test3E;
      ok = ok && test3E;

      // TEST 3F: Real 4-Seat Cabin Limit + Overflow Safe Assembly + AlienFleet
      // Escape Flyby
      playerChar.forceReturnToCarImmediate();
      for (int i = 0; i < 360; ++i) {
        npcSystem.tick(0.05f);
        gameManager.tick(0.05f);
        alienFleet.tick(
            0.05f, QVector3D(vehicleCtrl.posX(), 0.0f, vehicleCtrl.posZ()));
        if (npcSystem.passengerCount() >= 4 && alienFleet.activeShipCount() >= 1 && i >= 140)
          break;
      }
      const auto *pax3 = npcSystem.findNpc(QStringLiteral("st_pax_3"));
      const bool seatCapOk =
          (npcSystem.passengerCount() == 4) &&
          (npcSystem.passengerCount() <= npcSystem.maxSeats()) && pax3 &&
          (pax3->state == NpcSystem::Safe) &&
          (gameManager.assemblySafeCount() >= 1);
      const bool fleetActiveOk = (alienFleet.activeShipCount() >= 1);
      const bool routeEscapeOk = (missionSystem.routedDistM() > 200.0f &&
                                  missionSystem.routedDistM() < 5000.0f);
      const bool test3F = seatCapOk && fleetActiveOk && routeEscapeOk;
      qInfo() << "[Test 3F: 4-Seat Cap & Escape Fleet] pax="
              << npcSystem.passengerCount()
              << "asmSafe=" << gameManager.assemblySafeCount()
              << "ships=" << alienFleet.activeShipCount()
              << "escapeRouteM=" << missionSystem.routedDistM()
              << "PASS=" << test3F;
      ok = ok && test3F;

      // TEST 3G: JU Gate 3 Shelter Arrival, Gate Lock, Prof. Sen Reunion, M03
      // Unlocked (Not Auto-Started) & Save/Load
      vehicleCtrl.teleportToPose(missionSystem.targetEastM(), 0.0f,
                                 -missionSystem.targetNorthM(), -158.8f);
      for (int i = 0; i < 50; ++i) {
        missionSystem.update(vehicleCtrl.posX(), vehicleCtrl.posY(),
                             vehicleCtrl.posZ(), 0.0f, 0.05f);
        gameManager.tick(0.05f);
        npcSystem.tick(0.05f);
      }
      const bool shelterEntered =
          (gameManager.openingStage() == GameManager::StageM02ShelterArrival) &&
          vehicleCtrl.gateController()->isLocked() &&
          (dialogueSystem.currentDialogueId() ==
           QStringLiteral("DLG_M02_GOPAL_INTRO"));
      for (int i = 0; i < 800 && gameManager.openingStage() ==
                                     GameManager::StageM02ShelterArrival;
           ++i) {
        gameManager.tick(0.05f);
        npcSystem.tick(0.05f);
      }
      const auto *miraSafe = npcSystem.findNpc(QStringLiteral("mira"));
      const auto *senSafe = npcSystem.findNpc(QStringLiteral("prof_sen"));
      const bool m02DoneOk =
          (gameManager.openingStage() == GameManager::StageM02Complete) &&
          gameManager.m02Complete() && gameManager.m03Available() &&
          gameManager.showM02AnalysisPanel() &&
          (npcSystem.safeAssemblyCount() == 4) &&
          miraSafe && (miraSafe->state == NpcSystem::Safe) &&
          senSafe && (senSafe->state == NpcSystem::Safe) &&
          (missionSystem.missionId() !=
           QStringLiteral("M03_BREAKING_ROADS")); // NOT auto-started!

      gameManager.saveCurrentSlot();
      gameManager.returnToMainMenu();
      const bool reloadedOk =
          gameManager.continueSlot(2) && gameManager.m02Complete() &&
          gameManager.m03Available() && gameManager.signalRecordingRecovered();
      gameManager.startExploreMap(QStringLiteral("ju_gate"));
      const bool exploreIsolated =
          (gameManager.state() == GameManager::ExploreMap) &&
          !gameManager.stationSceneActive() &&
          !gameManager.kaelVorBroadcastActive() &&
          (trafficSystem.emergencyState() == TrafficSystem::EmergencyNormal);
      const bool test3G =
          shelterEntered && m02DoneOk && reloadedOk && exploreIsolated;
      qInfo() << "[Test 3G: Shelter Reunion, M03 Unlock & Save/Load] shelter="
              << shelterEntered << "m02Done=" << m02DoneOk
              << "reloaded=" << reloadedOk
              << "exploreIsolated=" << exploreIsolated << "PASS=" << test3G;
      ok = ok && test3G;

      gameManager.returnToMainMenu();
      qInfo() << "=== [StoryPart3Suite] ALL PASSED=" << ok << " ===";
      QCoreApplication::exit(ok ? 0 : 1);
    });
  }

  return app.exec();
}
