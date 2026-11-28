#include "TileBuilder.h"

#include <QDebug>
#include <QJSEngine>
#include <QMetaObject>
#include <QPointer>
#include <QThreadPool>
#include <algorithm>
#include <cmath>
#include <cstring>

Q_DECLARE_METATYPE(TileBuildResult)

namespace {

constexpr float kShowRadiusMeters = 750.0f;
constexpr float kUnloadRadiusMeters = 1100.0f;
constexpr float kShadowBoxRadiusMeters = 150.0f;

class TileWorker : public QRunnable {
public:
    TileWorker(QPointer<TileManager> manager, const MapLoader *loader, const TileContent *content)
        : m_manager(manager), m_loader(loader), m_content(content) {
        setAutoDelete(true);
    }

    void run() override {
        if (!m_manager || !m_loader || !m_content) return;

        QElapsedTimer timer;
        timer.start();

        TileBuildResult res;
        res.key = m_content->key;

        const MapData &data = m_loader->mapData();
        const auto &bInfos = m_loader->buildingInfos();
        const auto &nodeDegrees = m_loader->nodeDegrees();

        if (!m_content->roadSegments.empty()) {
            res.roads = GeometryBuilders::buildRoadMesh(data, *m_content);
            res.footpaths = GeometryBuilders::buildFootpathMesh(data, nodeDegrees, *m_content);
            res.roadMarkings = GeometryBuilders::buildRoadMarkingMesh(data, *m_content);
        }
        if (!m_content->buildingIndices.empty()) {
            res.buildings = GeometryBuilders::buildBuildingMesh(data, bInfos, *m_content);
        }
        if (!m_content->waterPolyIndices.empty() || !m_content->clippedWaterTris.empty() ||
            !m_content->waterLineSegments.empty()) {
            res.water = GeometryBuilders::buildWaterMesh(data, *m_content);
        }
        if (!m_content->parkIndices.empty() || !m_content->clippedParkTris.empty()) {
            res.parks = GeometryBuilders::buildParkMesh(data, *m_content);
        }
        if (!m_content->railSegments.empty()) {
            res.railways = GeometryBuilders::buildRailwayMesh(data, *m_content);
        }
        if (!m_content->treeIndices.empty()) {
            const auto &trees = data.trees();
            res.treePoints.reserve(m_content->treeIndices.size());
            for (int idx : m_content->treeIndices) {
                res.treePoints.push_back(trees[idx].pos);
            }
        }

        res.triangleCount = res.roads.triangleCount() + res.footpaths.triangleCount() +
                            res.roadMarkings.triangleCount() + res.buildings.triangleCount() +
                            res.water.triangleCount() + res.parks.triangleCount() +
                            res.railways.triangleCount() +
                            static_cast<int>(res.treePoints.size()) * 204;
        res.buildTimeMs = timer.elapsed();

        if (m_manager) {
            QMetaObject::invokeMethod(m_manager.data(), "onTileBuilt",
                                      Qt::QueuedConnection,
                                      Q_ARG(TileBuildResult, std::move(res)));
        }
    }

private:
    QPointer<TileManager> m_manager;
    const MapLoader *m_loader;
    const TileContent *m_content;
};

} // namespace

TileGeometry::TileGeometry(QQuick3DObject *parent)
    : QQuick3DGeometry(parent) {
}

void TileGeometry::setMeshData(const MeshData &mesh) {
    clear();
    if (mesh.isEmpty()) {
        update();
        return;
    }

    QByteArray vBytes(reinterpret_cast<const char *>(mesh.vertices.data()),
                      static_cast<int>(mesh.vertices.size() * sizeof(VertexPNColor)));
    QByteArray iBytes(reinterpret_cast<const char *>(mesh.indices.data()),
                      static_cast<int>(mesh.indices.size() * sizeof(uint32_t)));

    setVertexData(vBytes);
    setIndexData(iBytes);
    setStride(sizeof(VertexPNColor));
    setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
    setBounds(mesh.boundsMin, mesh.boundsMax);

    addAttribute(QQuick3DGeometry::Attribute::PositionSemantic, 0,
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::NormalSemantic, 3 * sizeof(float),
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::TexCoord0Semantic, 6 * sizeof(float),
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::ColorSemantic, 8 * sizeof(float),
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::TexCoord1Semantic, 12 * sizeof(float),
                 QQuick3DGeometry::Attribute::F32Type);
    addAttribute(QQuick3DGeometry::Attribute::IndexSemantic, 0,
                 QQuick3DGeometry::Attribute::U32Type);

    for (size_t s = 0; s < mesh.subsets.size(); ++s) {
        const auto &sub = mesh.subsets[s];
        addSubset(static_cast<int>(sub.offset), static_cast<int>(sub.count),
                  sub.boundsMin, sub.boundsMax, QString::number(s));
    }

    update();
}

TreeInstancing::TreeInstancing(QQuick3DObject *parent)
    : QQuick3DInstancing(parent) {
}

void TreeInstancing::setTrees(const std::vector<QPointF> &treePoints) {
    m_count = static_cast<int>(treePoints.size());
    m_instanceData.resize(m_count * sizeof(InstanceTableEntry));

    QVector3D bMin(1e9f, -1.0f, 1e9f);
    QVector3D bMax(-1e9f, 15.0f, -1e9f);

    auto *entries = reinterpret_cast<InstanceTableEntry *>(m_instanceData.data());
    for (int i = 0; i < m_count; ++i) {
        const QPointF &pt = treePoints[i];
        const uint64_t hx = static_cast<uint64_t>(std::llround(pt.x() * 100.0)) * 2654435761ULL;
        const uint64_t hy = static_cast<uint64_t>(std::llround(pt.y() * 100.0)) * 2246822519ULL;
        const uint64_t h = hx ^ hy;

        const float scaleXZ = 0.76f + 0.72f * (static_cast<float>(h & 0xFF) / 255.0f);
        const float scaleY = 0.72f + 0.68f * (static_cast<float>((h >> 8) & 0xFF) / 255.0f);
        const float yawDeg = 360.0f * (static_cast<float>((h >> 16) & 0xFF) / 255.0f);
        const float huePick = static_cast<float>((h >> 24) & 0xFF) / 255.0f;
        const float shade = 0.80f + 0.24f * (static_cast<float>((h >> 32) & 0xFF) / 255.0f);

        const float wx = static_cast<float>(pt.x());
        const float wz = static_cast<float>(-pt.y());
        bMin.setX(std::min(bMin.x(), wx - 5.0f));
        bMin.setZ(std::min(bMin.z(), wz - 5.0f));
        bMax.setX(std::max(bMax.x(), wx + 5.0f));
        bMax.setZ(std::max(bMax.z(), wz + 5.0f));

        const QVector3D pos(wx, 0.0f, wz);
        const QVector3D scale(scaleXZ, scaleY, scaleXZ);
        const QVector3D euler(0.0f, yawDeg, 0.0f);
        // Subtle natural variation from deep olive-green to muted yellow-green
        const float rMul = (0.86f + 0.24f * huePick) * shade;
        const float gMul = (0.94f + 0.10f * huePick) * shade;
        const float bMul = (0.82f - 0.08f * huePick) * shade;
        const QColor col = QColor::fromRgbF(std::clamp(rMul, 0.0f, 1.0f),
                                            std::clamp(gMul, 0.0f, 1.0f),
                                            std::clamp(bMul, 0.0f, 1.0f));

        entries[i] = calculateTableEntry(pos, scale, euler, col);
    }
    if (m_count > 0) {
        setShadowBoundsMinimum(bMin);
        setShadowBoundsMaximum(bMax);
    }
    markDirty();
}

QByteArray TreeInstancing::getInstanceBuffer(int *instanceCount) {
    if (instanceCount) {
        *instanceCount = m_count;
    }
    return m_instanceData;
}

TileEntry::~TileEntry() {
    delete roadGeo;
    delete footpathGeo;
    delete markingGeo;
    delete buildingGeo;
    delete waterGeo;
    delete parkGeo;
    delete railwayGeo;
    delete treeInstancing;
}

TileModel::TileModel(QObject *parent)
    : QAbstractListModel(parent) {
}

TileModel::~TileModel() = default;

int TileModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(m_entries.size());
}

QVariant TileModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= static_cast<int>(m_entries.size())) {
        return {};
    }
    const TileEntry *e = m_entries[index.row()].get();
    switch (role) {
    case RoadGeoRole:        return QVariant::fromValue(static_cast<QQuick3DGeometry *>(e->roadGeo));
    case FootpathGeoRole:    return QVariant::fromValue(static_cast<QQuick3DGeometry *>(e->footpathGeo));
    case MarkingGeoRole:     return QVariant::fromValue(static_cast<QQuick3DGeometry *>(e->markingGeo));
    case BuildingGeoRole:    return QVariant::fromValue(static_cast<QQuick3DGeometry *>(e->buildingGeo));
    case WaterGeoRole:       return QVariant::fromValue(static_cast<QQuick3DGeometry *>(e->waterGeo));
    case ParkGeoRole:        return QVariant::fromValue(static_cast<QQuick3DGeometry *>(e->parkGeo));
    case RailwayGeoRole:     return QVariant::fromValue(static_cast<QQuick3DGeometry *>(e->railwayGeo));
    case TreeInstancingRole: return QVariant::fromValue(static_cast<QQuick3DInstancing *>(e->treeInstancing));
    case HasRoadsRole:       return e->hasRoads;
    case HasFootpathsRole:   return e->hasFootpaths;
    case HasMarkingsRole:    return e->hasMarkings;
    case HasBuildingsRole:   return e->hasBuildings;
    case HasWaterRole:       return e->hasWater;
    case HasParksRole:       return e->hasParks;
    case HasRailwaysRole:    return e->hasRailways;
    case HasTreesRole:       return e->hasTrees;
    case TileVisibleRole:    return e->visible;
    case TileCastShadowRole: return e->castShadow;
    default:                 return {};
    }
}

QHash<int, QByteArray> TileModel::roleNames() const {
    return {
        {RoadGeoRole,        "roadGeo"},
        {FootpathGeoRole,    "footpathGeo"},
        {MarkingGeoRole,     "markingGeo"},
        {BuildingGeoRole,    "buildingGeo"},
        {WaterGeoRole,       "waterGeo"},
        {ParkGeoRole,        "parkGeo"},
        {RailwayGeoRole,     "railwayGeo"},
        {TreeInstancingRole, "treeInstancing"},
        {HasRoadsRole,       "hasRoads"},
        {HasFootpathsRole,   "hasFootpaths"},
        {HasMarkingsRole,    "hasMarkings"},
        {HasBuildingsRole,   "hasBuildings"},
        {HasWaterRole,       "hasWater"},
        {HasParksRole,       "hasParks"},
        {HasRailwaysRole,    "hasRailways"},
        {HasTreesRole,       "hasTrees"},
        {TileVisibleRole,    "tileVisible"},
        {TileCastShadowRole, "tileCastShadow"}
    };
}

void TileModel::addTile(std::unique_ptr<TileEntry> entry) {
    const int row = static_cast<int>(m_entries.size());
    beginInsertRows(QModelIndex(), row, row);
    m_entries.push_back(std::move(entry));
    endInsertRows();
}

void TileModel::removeTileAt(int row) {
    if (row < 0 || row >= static_cast<int>(m_entries.size())) return;
    beginRemoveRows(QModelIndex(), row, row);
    m_entries.erase(m_entries.begin() + row);
    endRemoveRows();
}

void TileModel::setTileVisibility(int row, bool vis, bool castShad) {
    if (row < 0 || row >= static_cast<int>(m_entries.size())) return;
    const bool visChanged = (m_entries[row]->visible != vis);
    const bool shadChanged = (m_entries[row]->castShadow != castShad);
    if (!visChanged && !shadChanged) return;
    m_entries[row]->visible = vis;
    m_entries[row]->castShadow = castShad;
    const QModelIndex idx = index(row);
    QList<int> roles;
    if (visChanged) roles << TileVisibleRole;
    if (shadChanged) roles << TileCastShadowRole;
    emit dataChanged(idx, idx, roles);
}

int TileModel::findRow(const TileKey &key) const {
    for (int i = 0; i < static_cast<int>(m_entries.size()); ++i) {
        if (m_entries[i]->key == key) return i;
    }
    return -1;
}

const TileEntry *TileModel::entryAt(int row) const {
    if (row < 0 || row >= static_cast<int>(m_entries.size())) return nullptr;
    return m_entries[row].get();
}

TileManager::TileManager(MapLoader *loader, QObject *parent)
    : QObject(parent), m_loader(loader), m_tileModel(new TileModel(this)) {
    qRegisterMetaType<TileBuildResult>("TileBuildResult");

    m_groundGeo = new TileGeometry();
    QJSEngine::setObjectOwnership(m_groundGeo, QJSEngine::CppOwnership);
    m_groundGeo->setMeshData(GeometryBuilders::buildGroundMesh(m_loader->mapData().totalBounds()));

    m_treeUnitGeo = new TileGeometry();
    QJSEngine::setObjectOwnership(m_treeUnitGeo, QJSEngine::CppOwnership);
    m_treeUnitGeo->setMeshData(GeometryBuilders::buildTreeUnitMesh());
    // Expand unit geometry bounds to cover map extent so camera frustum culling
    // does not cull far-from-origin instanced tree models.
    m_treeUnitGeo->setBounds(QVector3D(-8000.0f, -10.0f, -8000.0f),
                             QVector3D(8000.0f, 100.0f, 8000.0f));
    m_treeUnitGeo->update();
}

TileManager::~TileManager() {
    QThreadPool::globalInstance()->waitForDone();
    delete m_groundGeo;
    delete m_treeUnitGeo;
}

float TileManager::distanceToTile(const TileKey &key, float camX, float camZ) const {
    const float minX = static_cast<float>(key.tx) * TILE_SIZE;
    const float maxX = minX + TILE_SIZE;
    const float maxZ = -static_cast<float>(key.ty) * TILE_SIZE;
    const float minZ = maxZ - TILE_SIZE;

    float dx = 0.0f;
    if (camX < minX) dx = minX - camX;
    else if (camX > maxX) dx = camX - maxX;

    float dz = 0.0f;
    if (camZ < minZ) dz = minZ - camZ;
    else if (camZ > maxZ) dz = camZ - maxZ;

    return std::sqrt(dx * dx + dz * dz);
}

void TileManager::updateCamera(float camX, float camY, float camZ) {
    updateCameraView(camX, camY, camZ, -162.0f, -12.0f, 1280.0f, 800.0f);
}

void TileManager::updateCameraView(float camX, float camY, float camZ,
                                   float yawDeg, float pitchDeg, float viewW, float viewH,
                                   float shadowRadius) {
    m_camX = camX;
    m_camY = camY;
    m_camZ = camZ;
    m_shadowRadius = shadowRadius;

    const TileKey camTile = MapLoader::worldToTile(camX, -camZ);
    const QString tileStr = QString("(%1, %2)").arg(camTile.tx).arg(camTile.ty);
    if (tileStr != m_currentTileText) {
        m_currentTileText = tileStr;
    }

    for (int row = m_tileModel->count() - 1; row >= 0; --row) {
        const TileEntry *e = m_tileModel->entryAt(row);
        const float dist = distanceToTile(e->key, camX, camZ);
        if (dist > kUnloadRadiusMeters) {
            m_tileModel->removeTileAt(row);
        } else {
            m_tileModel->setTileVisibility(row, dist <= kShowRadiusMeters, dist <= m_shadowRadius);
        }
    }

    struct Candidate {
        TileKey key;
        float dist;
        const TileContent *content;
    };
    std::vector<Candidate> toBuild;

    const int rangeTiles = static_cast<int>(std::ceil(kShowRadiusMeters / TILE_SIZE)) + 1;
    for (int dy = -rangeTiles; dy <= rangeTiles; ++dy) {
        for (int dx = -rangeTiles; dx <= rangeTiles; ++dx) {
            TileKey key{camTile.tx + dx, camTile.ty + dy};
            const float dist = distanceToTile(key, camX, camZ);
            if (dist > kShowRadiusMeters) continue;

            if (m_tileModel->findRow(key) >= 0) continue;
            if (m_inFlight.contains(key)) continue;

            const TileContent *tc = m_loader->tileContent(key);
            if (!tc || tc->isEmpty()) continue;

            toBuild.push_back({key, dist, tc});
        }
    }

    std::sort(toBuild.begin(), toBuild.end(), [](const Candidate &a, const Candidate &b) {
        return a.dist < b.dist;
    });

    if (!m_initialBatchStarted && !toBuild.empty()) {
        m_initialBatchStarted = true;
        m_initialTimer.start();
        for (const Candidate &c : toBuild) {
            m_initialRequired.insert(c.key);
        }
        m_initialTotal = m_initialRequired.size();
        m_initialCompleted = 0;
        m_loadingProgress = 0.0f;
        m_initialLoadingDone = false;
        emit loadingStateChanged();
    } else if (!m_initialBatchStarted && toBuild.empty()) {
        m_initialBatchStarted = true;
        m_loadingProgress = 1.0f;
        m_initialLoadingDone = true;
        emit loadingStateChanged();
    }

    for (const Candidate &c : toBuild) {
        m_inFlight.insert(c.key);
        QThreadPool::globalInstance()->start(new TileWorker(this, m_loader, c.content));
    }

    const float ldx = camX - m_lastLandmarkCamX;
    const float ldz = camZ - m_lastLandmarkCamZ;
    const float dyaw = std::abs(yawDeg - m_lastLandmarkYaw);
    const float dpitch = std::abs(pitchDeg - m_lastLandmarkPitch);
    if (ldx * ldx + ldz * ldz >= 9.0f || dyaw >= 2.0f || dpitch >= 2.0f) {
        m_lastLandmarkCamX = camX;
        m_lastLandmarkCamZ = camZ;
        m_lastLandmarkYaw = yawDeg;
        m_lastLandmarkPitch = pitchDeg;
        m_nearbyLandmarks = m_loader->nearbyLandmarks(camX, camY, camZ, yawDeg, pitchDeg, viewW, viewH, 300.0f);
        emit nearbyLandmarksChanged();
    }

    refreshStatsAndVisibility();
}

void TileManager::onTileBuilt(TileBuildResult result) {
    m_inFlight.remove(result.key);

    if (!m_initialLoadingDone && m_initialRequired.contains(result.key)) {
        m_initialCompleted++;
        m_loadingProgress = m_initialTotal > 0
                                ? static_cast<float>(m_initialCompleted) / static_cast<float>(m_initialTotal)
                                : 1.0f;
        if (m_initialCompleted >= m_initialTotal) {
            m_initialLoadingDone = true;
        }
        emit loadingStateChanged();
    }

    const float dist = distanceToTile(result.key, m_camX, m_camZ);
    if (dist > kUnloadRadiusMeters || m_tileModel->findRow(result.key) >= 0) {
        if (m_initialLoadingDone && m_initialCompleted == m_initialTotal) {
            m_initialCompleted = -1;
            qInfo() << "[TileBuilder] Initial scene ready:" << m_tilesBuiltCount
                    << "tiles built in" << m_initialTimer.elapsed() << "ms |"
                    << m_totalTriangles << "triangles |"
                    << m_visibleTreeCount << "instanced trees";
        }
        return;
    }

    auto entry = std::make_unique<TileEntry>();
    entry->key = result.key;
    entry->visible = (dist <= kShowRadiusMeters);
    entry->castShadow = (dist <= m_shadowRadius);
    entry->triangleCount = result.triangleCount;
    entry->treeCount = static_cast<int>(result.treePoints.size());

    if (!result.roads.isEmpty()) {
        entry->roadGeo = new TileGeometry();
        QJSEngine::setObjectOwnership(entry->roadGeo, QJSEngine::CppOwnership);
        entry->roadGeo->setMeshData(result.roads);
        entry->hasRoads = true;
    }
    if (!result.footpaths.isEmpty()) {
        entry->footpathGeo = new TileGeometry();
        QJSEngine::setObjectOwnership(entry->footpathGeo, QJSEngine::CppOwnership);
        entry->footpathGeo->setMeshData(result.footpaths);
        entry->hasFootpaths = true;
    }
    if (!result.roadMarkings.isEmpty()) {
        entry->markingGeo = new TileGeometry();
        QJSEngine::setObjectOwnership(entry->markingGeo, QJSEngine::CppOwnership);
        entry->markingGeo->setMeshData(result.roadMarkings);
        entry->hasMarkings = true;
    }
    if (!result.buildings.isEmpty()) {
        entry->buildingGeo = new TileGeometry();
        QJSEngine::setObjectOwnership(entry->buildingGeo, QJSEngine::CppOwnership);
        entry->buildingGeo->setMeshData(result.buildings);
        entry->hasBuildings = true;
    }
    if (!result.water.isEmpty()) {
        entry->waterGeo = new TileGeometry();
        QJSEngine::setObjectOwnership(entry->waterGeo, QJSEngine::CppOwnership);
        entry->waterGeo->setMeshData(result.water);
        entry->hasWater = true;
    }
    if (!result.parks.isEmpty()) {
        entry->parkGeo = new TileGeometry();
        QJSEngine::setObjectOwnership(entry->parkGeo, QJSEngine::CppOwnership);
        entry->parkGeo->setMeshData(result.parks);
        entry->hasParks = true;
    }
    if (!result.railways.isEmpty()) {
        entry->railwayGeo = new TileGeometry();
        QJSEngine::setObjectOwnership(entry->railwayGeo, QJSEngine::CppOwnership);
        entry->railwayGeo->setMeshData(result.railways);
        entry->hasRailways = true;
    }
    if (!result.treePoints.empty()) {
        entry->treeInstancing = new TreeInstancing();
        QJSEngine::setObjectOwnership(entry->treeInstancing, QJSEngine::CppOwnership);
        entry->treeInstancing->setTrees(result.treePoints);
        entry->hasTrees = true;
    }

    m_tilesBuiltCount++;
    m_tileModel->addTile(std::move(entry));
    refreshStatsAndVisibility();

    qInfo() << "[TileBuilder] Built tile (" << result.key.tx << "," << result.key.ty << ") in"
            << result.buildTimeMs << "ms |" << result.triangleCount << "tris | Total tiles:"
            << m_tilesBuiltCount << "| Visible tris:" << m_totalTriangles
            << "| Instanced trees:" << m_visibleTreeCount;

    if (m_initialLoadingDone && m_initialCompleted == m_initialTotal) {
        m_initialCompleted = -1;
        qInfo() << "[TileBuilder] Initial scene ready:" << m_tilesBuiltCount
                << "tiles built in" << m_initialTimer.elapsed() << "ms |"
                << m_totalTriangles << "triangles |"
                << m_visibleTreeCount << "instanced trees";
    }
}

void TileManager::refreshStatsAndVisibility() {
    int visCount = 0;
    qint64 tris = 0;
    int trees = 0;
    for (int i = 0; i < m_tileModel->count(); ++i) {
        const TileEntry *e = m_tileModel->entryAt(i);
        if (e && e->visible) {
            visCount++;
            tris += e->triangleCount;
            trees += e->treeCount;
        }
    }
    m_visibleTileCount = visCount;
    m_totalTriangles = tris;
    m_visibleTreeCount = trees;
    emit statsChanged();
}
