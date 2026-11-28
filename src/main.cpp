#include "CampusBuilder.h"
#include "CarModelGeometry.h"
#include "CollisionDebugGeometry.h"
#include "KolkataMinimap.h"
#include "FacadeAtlas.h"
#include "LandmarkBuilder.h"
#include "MapLoader.h"
#include "StreetFurniture.h"
#include "TextureGenerator.h"
#include "TileBuilder.h"
#include "TrafficSystem.h"
#include "VehicleController.h"
#include "KolkataMinimap.h"

#include <QDebug>
#include <QGuiApplication>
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

    qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &context, const QString &msg) {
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
    qmlRegisterType<CollisionDebugGeometry>("KolkataEscape", 1, 0, "CollisionDebugGeometry");
    qmlRegisterUncreatableType<VehicleController>("KolkataEscape", 1, 0, "VehicleController", "VehicleController is provided via context property");
    qmlRegisterType<KolkataMinimap>("KolkataEscape", 1, 0, "KolkataMinimap");

    TileManager tileManager(&loader);

    LandmarkBuilder landmarkBuilder;
    landmarkBuilder.build();

    CampusBuilder campusBuilder;
    campusBuilder.build(loader);

    StreetFurniture streetFurniture(&loader);
    streetFurniture.initialize();

    TrafficSystem trafficSystem(&loader);
    trafficSystem.initialize();

    CarModel carModel;
    VehicleController vehicleCtrl;
    vehicleCtrl.initialize(&loader, &streetFurniture, &trafficSystem);
    vehicleCtrl.runDebugCollisionTest();
    vehicleCtrl.runCameraTest(20.0f);
    vehicleCtrl.runCockpitCameraTest();
    vehicleCtrl.resetToRoad();

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("textureGen", &textureGen);
    engine.rootContext()->setContextProperty("facadeAtlas", &facadeAtlas);
    engine.rootContext()->setContextProperty("tileManager", &tileManager);
    engine.rootContext()->setContextProperty("landmarkBuilder", &landmarkBuilder);
    engine.rootContext()->setContextProperty("campusBuilder", &campusBuilder);
    engine.rootContext()->setContextProperty("streetFurniture", &streetFurniture);
    engine.rootContext()->setContextProperty("trafficSystem", &trafficSystem);
    engine.rootContext()->setContextProperty("carModel", &carModel);
    engine.rootContext()->setContextProperty("vehicleCtrl", &vehicleCtrl);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule("KolkataEscape", "Scene");

    if (app.arguments().contains("--test-gameplay-screenshot") || app.arguments().contains("--test-cockpit-screenshot")) {
        QTimer::singleShot(2500, [&]() {
            QList<QObject*> roots = engine.rootObjects();
            if (!roots.isEmpty()) {
                QQuickWindow *win = qobject_cast<QQuickWindow*>(roots.first());
                if (win) {
                    QMetaObject::invokeMethod(roots.first(), "startGameplay");
                    QTimer::singleShot(1500, [win]() {
                        QImage img = win->grabWindow();
                        img.save("gameplay_view_capture.png");
                        qInfo() << "[TEST SCREENSHOT] Saved gameplay view to gameplay_view_capture.png size:" << img.size();
                        QCoreApplication::exit(0);
                    });
                    return;
                }
            }
            QCoreApplication::exit(1);
        });
    }

    return app.exec();
}
