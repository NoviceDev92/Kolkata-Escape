#pragma once

#include <QQuickPaintedItem>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>
#include <QPointF>
#include <QVector>
#include <vector>
#include "VehicleController.h"

struct EscapeWaypoint {
    QString id;
    QString name;
    QString directionHint;
    QPointF pos; // world coordinates (x, z)
    float reachRadius;
};

class KolkataMinimap : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(VehicleController* vehicleCtrl READ vehicleCtrl WRITE setVehicleCtrl NOTIFY vehicleCtrlChanged)
    Q_PROPERTY(bool fullscreen READ isFullscreen WRITE setFullscreen NOTIFY fullscreenChanged)
    Q_PROPERTY(float rangeMeters READ rangeMeters WRITE setRangeMeters NOTIFY rangeMetersChanged)
    Q_PROPERTY(bool rotateWithPlayer READ rotateWithPlayer WRITE setRotateWithPlayer NOTIFY rotateWithPlayerChanged)
    Q_PROPERTY(QString nextWaypointName READ nextWaypointName NOTIFY waypointChanged)
    Q_PROPERTY(QString nextWaypointHint READ nextWaypointHint NOTIFY waypointChanged)
    Q_PROPERTY(float distanceToNextWaypoint READ distanceToNextWaypoint NOTIFY waypointChanged)
    Q_PROPERTY(float bearingToNextWaypoint READ bearingToNextWaypoint NOTIFY waypointChanged)
    Q_PROPERTY(float activeWaypointWorldX READ activeWaypointWorldX NOTIFY waypointChanged)
    Q_PROPERTY(float activeWaypointWorldZ READ activeWaypointWorldZ NOTIFY waypointChanged)
    Q_PROPERTY(int currentWaypointIndex READ currentWaypointIndex NOTIFY waypointChanged)
    Q_PROPERTY(int totalWaypoints READ totalWaypoints CONSTANT)
    Q_PROPERTY(float tacticalPanX READ tacticalPanX WRITE setTacticalPanX NOTIFY tacticalPanChanged)
    Q_PROPERTY(float tacticalPanZ READ tacticalPanZ WRITE setTacticalPanZ NOTIFY tacticalPanChanged)
    Q_PROPERTY(float tacticalZoom READ tacticalZoom WRITE setTacticalZoom NOTIFY tacticalZoomChanged)

public:
    explicit KolkataMinimap(QQuickItem *parent = nullptr);

    VehicleController* vehicleCtrl() const { return m_vehicleCtrl; }
    void setVehicleCtrl(VehicleController *vc);

    bool isFullscreen() const { return m_fullscreen; }
    void setFullscreen(bool fs);

    float rangeMeters() const { return m_rangeMeters; }
    void setRangeMeters(float r);

    bool rotateWithPlayer() const { return m_rotateWithPlayer; }
    void setRotateWithPlayer(bool rot);

    QString nextWaypointName() const;
    QString nextWaypointHint() const;
    float distanceToNextWaypoint() const { return m_distToNext; }
    float bearingToNextWaypoint() const { return m_bearingToNext; }
    float activeWaypointWorldX() const;
    float activeWaypointWorldZ() const;
    int currentWaypointIndex() const { return m_currentWaypointIdx; }
    int totalWaypoints() const { return static_cast<int>(m_waypoints.size()); }

    float tacticalPanX() const { return m_tacticalPanX; }
    void setTacticalPanX(float x);

    float tacticalPanZ() const { return m_tacticalPanZ; }
    void setTacticalPanZ(float z);

    float tacticalZoom() const { return m_tacticalZoom; }
    void setTacticalZoom(float z);

    void paint(QPainter *painter) override;

    Q_INVOKABLE void resetToFirstWaypoint();
    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();
    Q_INVOKABLE void pan(float dx, float dz);

signals:
    void vehicleCtrlChanged();
    void fullscreenChanged();
    void rangeMetersChanged();
    void rotateWithPlayerChanged();
    void waypointChanged();
    void tacticalPanChanged();
    void tacticalZoomChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private:
    void initWaypoints();
    void updateNavigationMetrics();
    void drawRadarMinimap(QPainter *painter);
    void drawTacticalFullscreenMap(QPainter *painter);

    VehicleController *m_vehicleCtrl = nullptr;

    bool m_fullscreen = false;
    float m_rangeMeters = 350.0f;
    bool m_rotateWithPlayer = true;

    float m_tacticalPanX = -300.0f;
    float m_tacticalPanZ = -1000.0f;
    float m_tacticalZoom = 1.0f;

    std::vector<EscapeWaypoint> m_waypoints;
    int m_currentWaypointIdx = 0;
    float m_distToNext = 0.0f;
    float m_bearingToNext = 0.0f;

    bool m_isMousePanning = false;
    QPointF m_lastMousePos;

    // Performance Optimization: Spatial Road Edge Cache & Render Throttling
    std::vector<const RoadEdge*> m_cachedNearbyEdges;
    float m_lastCacheX = 1e9f;
    float m_lastCacheZ = 1e9f;
    float m_lastPaintedYaw = -999.0f;
    float m_lastPaintedX = -999.0f;
    float m_lastPaintedZ = -999.0f;
    float m_pulseTimer = 0.0f;
};
