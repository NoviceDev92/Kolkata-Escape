#include "KolkataMinimap.h"
#include "MapLoader.h"
#include <cmath>
#include <algorithm>
#include <QFontMetrics>

KolkataMinimap::KolkataMinimap(QQuickItem *parent)
    : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton | Qt::RightButton);
    setAntialiasing(true);
    setSmooth(true);
    setOpaquePainting(false);
    setFlag(ItemHasContents, true);
    setRenderTarget(QQuickPaintedItem::FramebufferObject);
    initWaypoints();
}

void KolkataMinimap::initWaypoints() {
    m_waypoints.clear();
    // Real-world South Kolkata Evacuation Route (Northward along Raja S.C. Mullick Road to Gariahat)
    // In world coords: worldX = osmX, worldZ = -osmY
    m_waypoints.push_back({
        "wp_mullick_north",
        "Raja S.C. Mullick Rd (North)",
        "Drive NORTH straight ahead along Raja S.C. Mullick Road",
        QPointF(-135.0f, -420.0f),
        40.0f
    });
    m_waypoints.push_back({
        "wp_jadavpur_thana",
        "Jadavpur Police Station Junction",
        "Maintain northward heading past Jadavpur crossing",
        QPointF(-170.0f, -780.0f),
        55.0f
    });
    m_waypoints.push_back({
        "wp_anwar_shah",
        "Prince Anwar Shah Connector",
        "Navigate North past Jodhpur Park arterial junction",
        QPointF(-240.0f, -1180.0f),
        70.0f
    });
    m_waypoints.push_back({
        "wp_dhakuria",
        "Dhakuria Lake Bridge (Rabindra Sarobar)",
        "Cross railway flyover above Dhakuria Lake",
        QPointF(-480.0f, -1650.0f),
        85.0f
    });
    m_waypoints.push_back({
        "wp_southern_ave",
        "Golpark / Southern Avenue",
        "Maintain northward vector toward Ballygunge corridor",
        QPointF(-580.0f, -2350.0f),
        95.0f
    });
    m_waypoints.push_back({
        "wp_gariahat",
        "Gariahat Extraction Safe Zone",
        "EXTRACTION POINT: Reach the Gariahat Flyover Safe Corridor",
        QPointF(-588.9f, -3068.6f),
        120.0f
    });
}

void KolkataMinimap::setVehicleCtrl(VehicleController *vc) {
    if (m_vehicleCtrl == vc) return;
    if (m_vehicleCtrl) {
        disconnect(m_vehicleCtrl, nullptr, this, nullptr);
    }
    m_vehicleCtrl = vc;
    if (m_vehicleCtrl) {
        connect(m_vehicleCtrl, &VehicleController::poseChanged, this, [this]() {
            updateNavigationMetrics();
            if (!isVisible() || opacity() <= 0.01f) return;

            if (m_fullscreen) {
                float cx = m_vehicleCtrl->posX();
                float cz = m_vehicleCtrl->posZ();
                if (std::hypot(cx - m_lastPaintedX, cz - m_lastPaintedZ) > 4.0f) {
                    update();
                }
            } else {
                float cx = m_vehicleCtrl->posX();
                float cz = m_vehicleCtrl->posZ();
                float cyaw = m_vehicleCtrl->yawDeg();
                if (std::hypot(cx - m_lastPaintedX, cz - m_lastPaintedZ) > 0.35f ||
                    std::abs(cyaw - m_lastPaintedYaw) > 0.40f) {
                    update();
                }
            }
        });
    }
    emit vehicleCtrlChanged();
    updateNavigationMetrics();
    update();
}

void KolkataMinimap::setFullscreen(bool fs) {
    if (m_fullscreen == fs) return;
    m_fullscreen = fs;
    if (m_fullscreen) {
        if (m_vehicleCtrl) {
            m_tacticalPanX = m_vehicleCtrl->posX();
            m_tacticalPanZ = m_vehicleCtrl->posZ();
        }
    }
    emit fullscreenChanged();
    update();
}

void KolkataMinimap::setRangeMeters(float r) {
    float clamped = std::clamp(r, 100.0f, 1500.0f);
    if (std::abs(m_rangeMeters - clamped) > 0.5f) {
        m_rangeMeters = clamped;
        emit rangeMetersChanged();
        update();
    }
}

void KolkataMinimap::setRotateWithPlayer(bool rot) {
    if (m_rotateWithPlayer == rot) return;
    m_rotateWithPlayer = rot;
    emit rotateWithPlayerChanged();
    update();
}

void KolkataMinimap::setTacticalPanX(float x) {
    if (std::abs(m_tacticalPanX - x) > 0.1f) {
        m_tacticalPanX = x;
        emit tacticalPanChanged();
        update();
    }
}

void KolkataMinimap::setTacticalPanZ(float z) {
    if (std::abs(m_tacticalPanZ - z) > 0.1f) {
        m_tacticalPanZ = z;
        emit tacticalPanChanged();
        update();
    }
}

void KolkataMinimap::setTacticalZoom(float z) {
    float clamped = std::clamp(z, 0.35f, 4.0f);
    if (std::abs(m_tacticalZoom - clamped) > 0.01f) {
        m_tacticalZoom = clamped;
        emit tacticalZoomChanged();
        update();
    }
}

QString KolkataMinimap::nextWaypointName() const {
    if (m_waypoints.empty()) return "No Objective";
    return m_waypoints[m_currentWaypointIdx].name;
}

QString KolkataMinimap::nextWaypointHint() const {
    if (m_waypoints.empty()) return "Follow roads Northward";
    return m_waypoints[m_currentWaypointIdx].directionHint;
}

float KolkataMinimap::activeWaypointWorldX() const {
    if (m_waypoints.empty()) return 0.0f;
    return static_cast<float>(m_waypoints[m_currentWaypointIdx].pos.x());
}

float KolkataMinimap::activeWaypointWorldZ() const {
    if (m_waypoints.empty()) return 0.0f;
    return static_cast<float>(m_waypoints[m_currentWaypointIdx].pos.y());
}

void KolkataMinimap::resetToFirstWaypoint() {
    m_currentWaypointIdx = 0;
    updateNavigationMetrics();
    update();
}

void KolkataMinimap::zoomIn() {
    if (m_fullscreen) {
        setTacticalZoom(m_tacticalZoom * 1.25f);
    } else {
        setRangeMeters(m_rangeMeters * 0.8f);
    }
}

void KolkataMinimap::zoomOut() {
    if (m_fullscreen) {
        setTacticalZoom(m_tacticalZoom / 1.25f);
    } else {
        setRangeMeters(m_rangeMeters / 0.8f);
    }
}

void KolkataMinimap::pan(float dx, float dz) {
    setTacticalPanX(m_tacticalPanX + dx);
    setTacticalPanZ(m_tacticalPanZ + dz);
}

void KolkataMinimap::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    update();
}

void KolkataMinimap::itemChange(ItemChange change, const ItemChangeData &value) {
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged) {
        update();
    }
}

void KolkataMinimap::mousePressEvent(QMouseEvent *event) {
    if (m_fullscreen && event->button() == Qt::LeftButton) {
        m_isMousePanning = true;
        m_lastMousePos = event->position();
        event->accept();
    } else {
        QQuickPaintedItem::mousePressEvent(event);
    }
}

void KolkataMinimap::mouseMoveEvent(QMouseEvent *event) {
    if (m_fullscreen && m_isMousePanning) {
        QPointF delta = event->position() - m_lastMousePos;
        m_lastMousePos = event->position();
        float scaleM = (width() / 4000.0f) * m_tacticalZoom;
        if (scaleM > 1e-4f) {
            setTacticalPanX(m_tacticalPanX - static_cast<float>(delta.x()) / scaleM);
            setTacticalPanZ(m_tacticalPanZ + static_cast<float>(delta.y()) / scaleM);
        }
        event->accept();
    } else {
        QQuickPaintedItem::mouseMoveEvent(event);
    }
}

void KolkataMinimap::mouseReleaseEvent(QMouseEvent *event) {
    if (event->button() == Qt::LeftButton) {
        m_isMousePanning = false;
        event->accept();
    } else {
        QQuickPaintedItem::mouseReleaseEvent(event);
    }
}

void KolkataMinimap::wheelEvent(QWheelEvent *event) {
    if (m_fullscreen) {
        if (event->angleDelta().y() > 0) zoomIn();
        else if (event->angleDelta().y() < 0) zoomOut();
        event->accept();
    } else {
        QQuickPaintedItem::wheelEvent(event);
    }
}

void KolkataMinimap::updateNavigationMetrics() {
    if (!m_vehicleCtrl || m_waypoints.empty()) return;

    float carX = m_vehicleCtrl->posX();
    float carZ = m_vehicleCtrl->posZ();
    float carYaw = m_vehicleCtrl->yawDeg();

    const auto &wp = m_waypoints[m_currentWaypointIdx];
    float dx = static_cast<float>(wp.pos.x()) - carX;
    float dz = static_cast<float>(wp.pos.y()) - carZ;
    float dist = std::hypot(dx, dz);

    if (dist < wp.reachRadius && m_currentWaypointIdx + 1 < static_cast<int>(m_waypoints.size())) {
        m_currentWaypointIdx++;
        emit waypointChanged();
        const auto &nextWp = m_waypoints[m_currentWaypointIdx];
        dx = static_cast<float>(nextWp.pos.x()) - carX;
        dz = static_cast<float>(nextWp.pos.y()) - carZ;
        dist = std::hypot(dx, dz);
    }

    // Angle to target in world coordinates:
    // Forward in world is -Z (North = 0 deg), +X is East (90 deg), -X is West (-90 deg), +Z is South (180 deg)
    float worldAngleDeg = std::atan2(dx, -dz) * 180.0f / 3.14159265f;
    float relBearing = worldAngleDeg - carYaw;
    while (relBearing > 180.0f) relBearing -= 360.0f;
    while (relBearing < -180.0f) relBearing += 360.0f;

    bool changed = (std::abs(m_distToNext - dist) > 0.5f || std::abs(m_bearingToNext - relBearing) > 0.5f);
    m_distToNext = dist;
    m_bearingToNext = relBearing;

    if (changed) {
        emit waypointChanged();
    }
}

void KolkataMinimap::paint(QPainter *painter) {
    if (!isVisible() || opacity() <= 0.01f) return;
    if (!m_vehicleCtrl || width() <= 1 || height() <= 1) return;

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    if (m_fullscreen) {
        drawTacticalFullscreenMap(painter);
    } else {
        drawRadarMinimap(painter);
    }
}

void KolkataMinimap::drawRadarMinimap(QPainter *painter) {
    const float w = static_cast<float>(width());
    const float h = static_cast<float>(height());
    const float radius = std::min(w, h) * 0.48f;
    const QPointF center(w * 0.5f, h * 0.5f);

    float carX = m_vehicleCtrl->posX();
    float carZ = m_vehicleCtrl->posZ();
    float carYaw = m_vehicleCtrl->yawDeg();

    m_lastPaintedX = carX;
    m_lastPaintedZ = carZ;
    m_lastPaintedYaw = carYaw;

    // 1. Circular Radar Clipping
    QPainterPath clipPath;
    clipPath.addEllipse(center, radius, radius);
    painter->save();
    painter->setClipPath(clipPath);

    // Dark Radar Base
    QRadialGradient bgGrad(center, radius);
    bgGrad.setColorAt(0.0, QColor(16, 24, 38, 245));
    bgGrad.setColorAt(0.85, QColor(10, 15, 25, 250));
    bgGrad.setColorAt(1.0, QColor(6, 9, 16, 255));
    painter->fillRect(0, 0, static_cast<int>(w), static_cast<int>(h), bgGrad);

    // 2. Concentric Range Rings
    QPen ringPen(QColor(80, 110, 150, 60), 1.0, Qt::DashLine);
    painter->setPen(ringPen);
    painter->setBrush(Qt::NoBrush);
    for (float rFrac : {0.33f, 0.66f, 1.0f}) {
        painter->drawEllipse(center, radius * rFrac, radius * rFrac);
    }

    // Range distance labels
    painter->setPen(QColor(140, 165, 195, 140));
    QFont font = painter->font();
    font.setPixelSize(9);
    font.setFamily("Consolas");
    painter->setFont(font);
    painter->drawText(QPointF(center.x() + 4, center.y() - radius * 0.33f - 2), QString::number(std::round(m_rangeMeters * 0.33f)) + "m");
    painter->drawText(QPointF(center.x() + 4, center.y() - radius * 0.66f - 2), QString::number(std::round(m_rangeMeters * 0.66f)) + "m");

    // 3. World Coordinate Transform
    painter->save();
    painter->translate(center);
    if (m_rotateWithPlayer) {
        painter->rotate(carYaw - 180.0f);
    }
    float scaleFactor = radius / m_rangeMeters;
    painter->scale(scaleFactor, scaleFactor);
    painter->translate(-carX, -carZ);

    const MapLoader *loader = m_vehicleCtrl->mapLoader();
    if (loader) {
        const float visR = m_rangeMeters * 1.5f;

        // Dynamic spatial cache: only scan 60,000 edges when car moves > 45m
        if (std::hypot(carX - m_lastCacheX, carZ - m_lastCacheZ) > 45.0f || m_cachedNearbyEdges.empty()) {
            m_lastCacheX = carX;
            m_lastCacheZ = carZ;
            m_cachedNearbyEdges.clear();
            const auto &allEdges = loader->mapData().edges();
            const float cacheRadius = visR + 50.0f;
            for (const auto &edge : allEdges) {
                if (edge.points.size() < 2) continue;
                float edgeWorldMinZ = -static_cast<float>(edge.bounds.bottom());
                float edgeWorldMaxZ = -static_cast<float>(edge.bounds.top());
                if (edgeWorldMinZ > carZ + cacheRadius || edgeWorldMaxZ < carZ - cacheRadius) continue;
                if (edge.bounds.left() > carX + cacheRadius || edge.bounds.right() < carX - cacheRadius) continue;
                m_cachedNearbyEdges.push_back(&edge);
            }
        }

        // Draw Cached Nearby OpenStreetMap Roads (~150 edges instead of 60,000!)
        QPen primaryRoadPen(QColor(255, 180, 40, 230), 4.5f / scaleFactor, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        QPen secondaryRoadPen(QColor(85, 105, 130, 180), 2.5f / scaleFactor, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);

        for (const auto *pEdge : m_cachedNearbyEdges) {
            const auto &edge = *pEdge;
            if (edge.points.size() < 2) continue;
            // Quick bounding box check: edge.bounds is in (x, y) where y = -worldZ
            float edgeWorldMinZ = -static_cast<float>(edge.bounds.bottom());
            float edgeWorldMaxZ = -static_cast<float>(edge.bounds.top());
            if (edgeWorldMinZ > carZ + visR || edgeWorldMaxZ < carZ - visR) continue;
            if (edge.bounds.left() > carX + visR || edge.bounds.right() < carX - visR) continue;

            bool isPrimary = (edge.highwayType == HighwayType::Primary ||
                              edge.highwayType == HighwayType::Secondary ||
                              edge.highwayType == HighwayType::MotorwayTrunk);

            painter->setPen(isPrimary ? primaryRoadPen : secondaryRoadPen);

            QPainterPath roadPath;
            bool first = true;
            for (const auto &pt : edge.points) {
                float wx = static_cast<float>(pt.x());
                float wz = -static_cast<float>(pt.y());
                if (first) {
                    roadPath.moveTo(wx, wz);
                    first = false;
                } else {
                    roadPath.lineTo(wx, wz);
                }
            }
            painter->drawPath(roadPath);
        }

        // Water bodies (Ponds & Lakes)
        const auto &waterPolys = loader->mapData().waterPolys();
        QColor waterColor(20, 60, 100, 140);
        painter->setPen(Qt::NoPen);
        painter->setBrush(waterColor);
        for (const auto &wp : waterPolys) {
            if (wp.rings.empty()) continue;
            QPainterPath wPath;
            for (const auto &poly : wp.rings) {
                if (poly.isEmpty()) continue;
                wPath.moveTo(poly[0].x(), -poly[0].y());
                for (int i = 1; i < poly.size(); ++i) {
                    wPath.lineTo(poly[i].x(), -poly[i].y());
                }
                wPath.closeSubpath();
            }
            painter->drawPath(wPath);
        }
    }

    // 4. Escape Route Corridor (Cyan Polyline connecting all waypoints)
    if (m_waypoints.size() >= 2) {
        QPen escapeGlowPen(QColor(0, 240, 255, 70), 9.0f / scaleFactor, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        QPen escapeCorePen(QColor(0, 240, 255, 240), 3.5f / scaleFactor, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin);

        QPainterPath escapePath;
        escapePath.moveTo(m_waypoints[0].pos.x(), m_waypoints[0].pos.y());
        for (size_t i = 1; i < m_waypoints.size(); ++i) {
            escapePath.lineTo(m_waypoints[i].pos.x(), m_waypoints[i].pos.y());
        }

        painter->setBrush(Qt::NoBrush);
        painter->setPen(escapeGlowPen);
        painter->drawPath(escapePath);
        painter->setPen(escapeCorePen);
        painter->drawPath(escapePath);

        // Draw Waypoint Markers
        for (size_t i = 0; i < m_waypoints.size(); ++i) {
            float wx = static_cast<float>(m_waypoints[i].pos.x());
            float wz = static_cast<float>(m_waypoints[i].pos.y());
            bool isActive = (static_cast<int>(i) == m_currentWaypointIdx);
            bool isCompleted = (static_cast<int>(i) < m_currentWaypointIdx);

            float pRad = (isActive ? 9.0f : 5.5f) / scaleFactor;
            painter->setPen(QPen(isActive ? QColor(255, 200, 50) : (isCompleted ? QColor(50, 220, 120) : QColor(100, 140, 180)), 1.5f / scaleFactor));
            painter->setBrush(isActive ? QColor(255, 170, 0, 220) : (isCompleted ? QColor(30, 180, 90, 200) : QColor(30, 45, 65, 180)));
            painter->drawEllipse(QPointF(wx, wz), pRad, pRad);
        }
    }

    painter->restore(); // Restore world transform

    // 5. Draw Player Rig Chevron & Headlight Cone at Screen Center
    painter->save();
    painter->translate(center);
    if (!m_rotateWithPlayer) {
        painter->rotate(-(carYaw - 180.0f));
    }

    // Forward Headlight Beam Cone
    QPainterPath conePath;
    conePath.moveTo(0, -6);
    conePath.lineTo(-24, -58);
    conePath.lineTo(24, -58);
    conePath.closeSubpath();
    QLinearGradient coneGrad(0, -6, 0, -58);
    coneGrad.setColorAt(0.0, QColor(255, 240, 180, 90));
    coneGrad.setColorAt(1.0, QColor(255, 240, 180, 0));
    painter->setPen(Qt::NoPen);
    painter->setBrush(coneGrad);
    painter->drawPath(conePath);

    // Player Vehicle Chevron
    QPolygonF carArrow;
    carArrow << QPointF(0, -11) << QPointF(7, 8) << QPointF(0, 4) << QPointF(-7, 8);
    painter->setPen(QPen(QColor(255, 255, 255), 1.5));
    painter->setBrush(QColor(0, 230, 255));
    painter->drawPolygon(carArrow);
    painter->restore();

    // 6. Off-Screen Waypoint Pointer (Pins to edge of radar disc)
    if (!m_waypoints.empty()) {
        const auto &activeWp = m_waypoints[m_currentWaypointIdx];
        float dx = static_cast<float>(activeWp.pos.x()) - carX;
        float dz = static_cast<float>(activeWp.pos.y()) - carZ;
        float dist = std::hypot(dx, dz);

        if (dist > m_rangeMeters * 0.85f) {
            float angleRad = std::atan2(dx, -dz);
            if (m_rotateWithPlayer) {
                angleRad -= (carYaw - 180.0f) * 3.14159265f / 180.0f;
            }
            float pinX = center.x() + (radius - 12.0f) * std::sin(angleRad);
            float pinY = center.y() - (radius - 12.0f) * std::cos(angleRad);

            painter->save();
            painter->translate(pinX, pinY);
            painter->rotate(angleRad * 180.0f / 3.14159265f);

            // Glowing triangle arrow pointing outwards
            QPolygonF ptr;
            ptr << QPointF(0, -8) << QPointF(6, 4) << QPointF(-6, 4);
            painter->setPen(QPen(QColor(255, 255, 255), 1.0));
            painter->setBrush(QColor(255, 170, 0));
            painter->drawPolygon(ptr);
            painter->restore();
        }
    }

    // 7. North Indicator Tick (N)
    painter->save();
    float northAngle = m_rotateWithPlayer ? (180.0f - carYaw) : 0.0f;
    float nRad = (northAngle) * 3.14159265f / 180.0f;
    float nx = center.x() + (radius - 10.0f) * std::sin(nRad);
    float ny = center.y() - (radius - 10.0f) * std::cos(nRad);

    painter->setPen(QPen(QColor(240, 60, 60), 2.0));
    painter->setBrush(QColor(240, 60, 60));
    QFont nFont = painter->font();
    nFont.setPixelSize(10);
    nFont.setBold(true);
    painter->setFont(nFont);
    painter->drawText(QRectF(nx - 8, ny - 8, 16, 16), Qt::AlignCenter, "N");
    painter->restore();

    painter->restore(); // Restore clipping

    // 8. Outer Bezel & Crosshairs
    painter->setPen(QPen(QColor(255, 170, 0, 220), 2.0));
    painter->setBrush(Qt::NoBrush);
    painter->drawEllipse(center, radius, radius);

    // Cardinal tick marks
    painter->setPen(QPen(QColor(255, 170, 0, 180), 1.5));
    painter->drawLine(QPointF(center.x() - radius, center.y()), QPointF(center.x() - radius + 8, center.y()));
    painter->drawLine(QPointF(center.x() + radius - 8, center.y()), QPointF(center.x() + radius, center.y()));
    painter->drawLine(QPointF(center.x(), center.y() - radius), QPointF(center.x(), center.y() - radius + 8));
    painter->drawLine(QPointF(center.x(), center.y() + radius - 8), QPointF(center.x(), center.y() + radius));
}

void KolkataMinimap::drawTacticalFullscreenMap(QPainter *painter) {
    const float w = static_cast<float>(width());
    const float h = static_cast<float>(height());
    const QPointF center(w * 0.5f, h * 0.5f);

    float carX = m_vehicleCtrl->posX();
    float carZ = m_vehicleCtrl->posZ();
    float carYaw = m_vehicleCtrl->yawDeg();

    // 1. Dark Tactical Map Background
    painter->fillRect(0, 0, static_cast<int>(w), static_cast<int>(h), QColor(9, 13, 22, 255));

    // 2. Tactical Coordinate Grid
    float scaleM = (w / 3800.0f) * m_tacticalZoom;

    painter->save();
    painter->translate(center);
    painter->scale(scaleM, scaleM);
    painter->translate(-m_tacticalPanX, -m_tacticalPanZ);

    const MapLoader *loader = m_vehicleCtrl->mapLoader();
    if (loader) {
        // Draw Water Bodies
        const auto &waterPolys = loader->mapData().waterPolys();
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(20, 55, 90, 200));
        for (const auto &wp : waterPolys) {
            for (const auto &poly : wp.rings) {
                if (poly.isEmpty()) continue;
                QPainterPath wPath;
                wPath.moveTo(poly[0].x(), -poly[0].y());
                for (int i = 1; i < poly.size(); ++i) wPath.lineTo(poly[i].x(), -poly[i].y());
                wPath.closeSubpath();
                painter->drawPath(wPath);
            }
        }

        // Draw Railways
        const auto &rails = loader->mapData().railways();
        QPen railPen(QColor(100, 115, 135, 180), 2.0f / scaleM, Qt::DashLine);
        painter->setPen(railPen);
        for (const auto &r : rails) {
            if (r.points.size() < 2) continue;
            QPainterPath rPath;
            rPath.moveTo(r.points[0].x(), -r.points[0].y());
            for (int i = 1; i < r.points.size(); ++i) rPath.lineTo(r.points[i].x(), -r.points[i].y());
            painter->drawPath(rPath);
        }

        // Draw Road Network
        const auto &edges = loader->mapData().edges();
        QPen primaryPen(QColor(255, 170, 0, 230), 4.0f / scaleM);
        QPen secondaryPen(QColor(70, 85, 105, 160), 1.8f / scaleM);

        for (const auto &e : edges) {
            if (e.points.size() < 2) continue;
            bool isPrimary = (e.highwayType == HighwayType::Primary ||
                              e.highwayType == HighwayType::Secondary ||
                              e.highwayType == HighwayType::MotorwayTrunk);
            painter->setPen(isPrimary ? primaryPen : secondaryPen);
            QPainterPath ep;
            ep.moveTo(e.points[0].x(), -e.points[0].y());
            for (int i = 1; i < e.points.size(); ++i) ep.lineTo(e.points[i].x(), -e.points[i].y());
            painter->drawPath(ep);
        }
    }

    // 3. Southern Earthquake Hazard Red Zone (Do Not Enter)
    QPainterPath hazardZone;
    hazardZone.addRect(-1200, 200, 2400, 1600);
    painter->setPen(QPen(QColor(230, 40, 40, 180), 2.0f / scaleM, Qt::DashLine));
    painter->setBrush(QColor(200, 30, 30, 45));
    painter->drawPath(hazardZone);

    // 4. Escape Corridor Line (Northward Path)
    QPen escapeGlow(QColor(0, 240, 255, 90), 12.0f / scaleM, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    QPen escapeLine(QColor(0, 240, 255, 255), 4.5f / scaleM, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    QPainterPath escPath;
    if (!m_waypoints.empty()) {
        escPath.moveTo(m_waypoints[0].pos.x(), m_waypoints[0].pos.y());
        for (size_t i = 1; i < m_waypoints.size(); ++i) {
            escPath.lineTo(m_waypoints[i].pos.x(), m_waypoints[i].pos.y());
        }
    }
    painter->setBrush(Qt::NoBrush);
    painter->setPen(escapeGlow);
    painter->drawPath(escPath);
    painter->setPen(escapeLine);
    painter->drawPath(escPath);

    // 5. Waypoint Pins and Labels
    QFont wpFont = painter->font();
    wpFont.setPixelSize(static_cast<int>(13.0f / scaleM));
    wpFont.setBold(true);
    wpFont.setFamily("Consolas");
    painter->setFont(wpFont);

    for (size_t i = 0; i < m_waypoints.size(); ++i) {
        float wx = static_cast<float>(m_waypoints[i].pos.x());
        float wz = static_cast<float>(m_waypoints[i].pos.y());
        bool isNext = (static_cast<int>(i) == m_currentWaypointIdx);
        bool isTarget = (i + 1 == m_waypoints.size());

        float pr = (isNext ? 12.0f : (isTarget ? 15.0f : 8.0f)) / scaleM;
        painter->setPen(QPen(QColor(255, 255, 255), 2.0f / scaleM));
        painter->setBrush(isTarget ? QColor(34, 197, 94) : (isNext ? QColor(255, 170, 0) : QColor(56, 189, 248)));
        painter->drawEllipse(QPointF(wx, wz), pr, pr);

        // Label
        painter->setPen(isNext ? QColor(255, 200, 50) : (isTarget ? QColor(74, 222, 128) : QColor(226, 232, 240)));
        painter->drawText(QPointF(wx + pr + 6.0f / scaleM, wz + 4.0f / scaleM), QString::number(i + 1) + ". " + m_waypoints[i].name);
    }

    // 6. Player Rig Marker
    painter->save();
    painter->translate(carX, carZ);
    painter->rotate(-(carYaw - 180.0f));

    // Vehicle icon
    QPolygonF carPoly;
    float cs = 14.0f / scaleM;
    carPoly << QPointF(0, -cs * 1.2f) << QPointF(cs * 0.7f, cs * 0.9f) << QPointF(0, cs * 0.5f) << QPointF(-cs * 0.7f, cs * 0.9f);
    painter->setPen(QPen(QColor(255, 255, 255), 2.0f / scaleM));
    painter->setBrush(QColor(0, 240, 255));
    painter->drawPolygon(carPoly);

    // Label
    painter->restore();
    painter->setPen(QColor(0, 240, 255));
    painter->drawText(QPointF(carX + 16.0f / scaleM, carZ + 5.0f / scaleM), "YOU ARE HERE");

    painter->restore(); // Restore tactical transform

    // 7. Tactical Frame Overlay & Compass Rose
    QPen framePen(QColor(56, 189, 248, 180), 2.0);
    painter->setPen(framePen);
    painter->setBrush(Qt::NoBrush);
    painter->drawRect(12, 12, static_cast<int>(w) - 24, static_cast<int>(h) - 24);

    // Corner targeting reticles
    for (const auto &p : {QPointF(12, 12), QPointF(w - 12, 12), QPointF(12, h - 12), QPointF(w - 12, h - 12)}) {
        painter->drawLine(p.x() - 8, p.y(), p.x() + 8, p.y());
        painter->drawLine(p.x(), p.y() - 8, p.x(), p.y() + 8);
    }
}
