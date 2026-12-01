#pragma once

#include "ElevationSystem.h"
#include "MapLoader.h"
#include "StreetFurniture.h"
#include "TileBuilder.h"

#include <QObject>
#include <QPointF>
#include <QQuick3DGeometry>
#include <QString>
#include <QVector3D>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

class TrafficSystem;

namespace story {

enum NavCellFlag : uint8_t {
    CellVoid       = 0,
    CellWalkable   = 1,
    CellBlocked    = 2,
    CellTransition = 3
};

struct NavWaypoint {
    QVector3D pos;
    int layer = 0;
};

struct DynamicNavObstacle {
    QString id;
    float x = 0.0f;
    float z = 0.0f;
    float radius = 2.0f;
    int layer = 0;
    bool active = true;
};

struct NavPathDebugRecord {
    QString ownerId;
    std::vector<QVector3D> points;
    QVector3D goal;
    bool failed = false;
};

} // namespace story

class NavigationSystem : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool debugOverlayVisible READ debugOverlayVisible WRITE setDebugOverlayVisible NOTIFY debugChanged)
    Q_PROPERTY(QQuick3DGeometry *debugGeometry READ debugGeometry CONSTANT)
    Q_PROPERTY(int loadedChunks READ loadedChunks NOTIFY statsChanged)
    Q_PROPERTY(int totalPathQueries READ totalPathQueries NOTIFY statsChanged)
    Q_PROPERTY(int failedPathQueries READ failedPathQueries NOTIFY statsChanged)
    Q_PROPERTY(int debugVertexCount READ debugVertexCount NOTIFY statsChanged)

public:
    explicit NavigationSystem(const MapLoader *loader, QObject *parent = nullptr);
    ~NavigationSystem() override;

    void initialize(const StreetFurniture *furniture, const TrafficSystem *traffic = nullptr);

    bool debugOverlayVisible() const { return m_debugVisible; }
    Q_INVOKABLE void setDebugOverlayVisible(bool visible);
    Q_INVOKABLE void toggleDebugOverlay() { setDebugOverlayVisible(!m_debugVisible); }
    QQuick3DGeometry *debugGeometry() const { return m_debugGeo; }

    int loadedChunks() const { return static_cast<int>(m_chunks.size()); }
    int totalPathQueries() const { return m_totalQueries; }
    int failedPathQueries() const { return m_failedQueries; }
    int debugVertexCount() const { return m_debugVertCount; }

    // Layer-aware surface & walkability queries (1.0 m grid resolution)
    int layerAt(float worldX, float worldZ, float refY) const;
    float surfaceHeightAt(float worldX, float worldZ, float refY, int *outLayer = nullptr) const;
    story::NavCellFlag cellAt(int gx, int gz, int layer) const;
    bool isWorldWalkable(float worldX, float worldZ, int layer) const;

    // Nearest walkable ground-safe point (e.g., car exit validation or A* endpoint snap)
    bool findNearestWalkable(float worldX, float worldZ, int layer, float maxRadiusM,
                             QVector3D &outPos) const;

    // Elevation-aware line-of-sight & solid collision check for character movement & camera
    bool isBlockedPoint(float worldX, float worldZ, float worldY, float radius = 0.35f) const;
    bool resolveCirclePush(float &worldX, float &worldZ, float worldY, float radius) const;
    bool hasWalkableLine(const QVector3D &a, const QVector3D &b, int layer) const;

    // Throttled A* pathfinding across walkable cells & valid ramps (layer 0 <-> layer 1)
    bool findPath(const QVector3D &start, const QVector3D &goal,
                  std::vector<story::NavWaypoint> &outPath,
                  const QString &debugOwner = QString(),
                  int maxExpansions = 4800);

    // Dynamic obstacles (barricades, closed shutters, debris)
    void setDynamicObstacle(const QString &id, float worldX, float worldZ, float radius, int layer, bool active);
    void clearDynamicObstacles();

    // Update F15 debug mesh around active viewer
    void updateDebugVisuals(float centerX, float centerY, float centerZ,
                            const std::vector<story::NavPathDebugRecord> &npcRecords);

signals:
    void debugChanged();
    void statsChanged();

private:
    static constexpr int kChunkSize = 32; // 32m x 32m sparse chunks of 1m cells
    static constexpr int kMaxCachedChunks = 192;

    struct ChunkKey {
        int cx = 0;
        int cz = 0;
        int layer = 0;
        bool operator==(const ChunkKey &o) const { return cx == o.cx && cz == o.cz && layer == o.layer; }
    };
    struct ChunkKeyHash {
        size_t operator()(const ChunkKey &k) const {
            return (static_cast<size_t>(k.cx + 4096) << 20) ^
                   (static_cast<size_t>(k.cz + 4096) << 4) ^
                   static_cast<size_t>(k.layer & 3);
        }
    };
    struct NavChunk {
        ChunkKey key;
        uint8_t cells[kChunkSize * kChunkSize]{};
    };

    const NavChunk *getOrBuildChunk(int cx, int cz, int layer) const;
    void rasterizeChunk(NavChunk &chunk) const;
    void evictOldChunksIfNeeded() const;
    void buildCampusWallSegments();

    const MapLoader *m_loader = nullptr;
    const StreetFurniture *m_furniture = nullptr;
    const TrafficSystem *m_traffic = nullptr;

    mutable std::unordered_map<ChunkKey, NavChunk, ChunkKeyHash> m_chunks;
    mutable std::list<ChunkKey> m_lru;

    struct WallSeg {
        float x0, z0, x1, z1;
    };
    std::vector<WallSeg> m_campusWalls;
    std::vector<bool> m_buildingSolid;
    std::vector<story::DynamicNavObstacle> m_dynamicObstacles;
    std::unordered_map<QString, story::NavPathDebugRecord> m_debugPaths;

    bool m_debugVisible = false;
    TileGeometry *m_debugGeo = nullptr;
    int m_totalQueries = 0;
    int m_failedQueries = 0;
    int m_debugVertCount = 0;
    float m_lastDebugX = 1e9f;
    float m_lastDebugZ = 1e9f;
    float m_debugAccum = 0.0f;
};
