#include "StorySlidePlayer.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPainter>
#include <QRadialGradient>
#include <QUrl>
#include <algorithm>
#include <cmath>

namespace {
QRectF readRect(const QJsonArray &arr, const QRectF &def) {
    if (arr.size() < 4) return def;
    return QRectF(arr[0].toDouble(), arr[1].toDouble(), arr[2].toDouble(), arr[3].toDouble());
}
} // namespace

StorySlidePlayer::StorySlidePlayer(QObject *parent)
    : QObject(parent) {
}

QString StorySlidePlayer::ensurePlaceholderImage(int index, const Slide &s) {
    QDir().mkpath(QStringLiteral("cache/slide_placeholders"));
    const QString outPath = QStringLiteral("cache/slide_placeholders/placeholder_%1.jpg").arg(index + 1, 2, 10, QChar('0'));
    if (QFileInfo::exists(outPath)) {
        return QUrl::fromLocalFile(QFileInfo(outPath).absoluteFilePath()).toString();
    }

    // Styled 16:9 (1920x1080) placeholder gradient + silhouette + subtle caption marker
    QImage img(1920, 1080, QImage::Format_RGB32);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient bg(0, 0, 0, 1080);
    if (index <= 2) {
        // Warm Kolkata dawn
        bg.setColorAt(0.0, QColor("#243B55"));
        bg.setColorAt(0.55, QColor("#C68B59"));
        bg.setColorAt(1.0, QColor("#141923"));
    } else if (index == 3) {
        // Crowded station teal/amber
        bg.setColorAt(0.0, QColor("#1A2A3A"));
        bg.setColorAt(0.6, QColor("#6E7B85"));
        bg.setColorAt(1.0, QColor("#10141C"));
    } else {
        // Sky omen / Incident lead
        bg.setColorAt(0.0, QColor("#3A1518"));
        bg.setColorAt(0.55, QColor("#B94822"));
        bg.setColorAt(1.0, QColor("#090B12"));
    }
    p.fillRect(img.rect(), bg);

    // Horizon cityscape silhouettes
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(12, 16, 26, 210));
    for (int i = 0; i < 28; ++i) {
        const int bx = i * 72;
        const int bh = 130 + ((i * 53 + index * 37) % 190);
        p.drawRect(bx, 740 - bh, 64, bh + 340);
    }

    // Subtle alien omen glow on slides 5..7
    if (index >= 4) {
        QRadialGradient glow(1240, 320, 420);
        glow.setColorAt(0.0, QColor(255, 160, 60, 175));
        glow.setColorAt(0.45, QColor(220, 65, 25, 75));
        glow.setColorAt(1.0, QColor(0, 0, 0, 0));
        p.fillRect(img.rect(), glow);
    }

    // Smooth radial vignette
    QRadialGradient vig(960, 540, 1180);
    vig.setColorAt(0.45, QColor(0, 0, 0, 0));
    vig.setColorAt(1.0, QColor(4, 6, 12, 195));
    p.fillRect(img.rect(), vig);

    // Top-right subtle placeholder tag (hidden behind actual 2.39:1 bar or unobtrusive)
    p.setPen(QColor(255, 224, 150, 90));
    p.setFont(QFont(QStringLiteral("Consolas"), 16));
    p.drawText(QRect(48, 990, 900, 40), Qt::AlignLeft | Qt::AlignVCenter,
               QStringLiteral("Placeholder Still %1/7 (%2)").arg(index + 1).arg(QFileInfo(s.imagePath).fileName()));
    p.end();
    img.save(outPath, "JPG", 88);
    return QUrl::fromLocalFile(QFileInfo(outPath).absoluteFilePath()).toString();
}

void StorySlidePlayer::registerGrabbedFallback(int slideOneBased, const QImage &img) {
    if (img.isNull() || slideOneBased < 1 || slideOneBased > static_cast<int>(m_slides.size())) return;
    Slide &s = m_slides[slideOneBased - 1];
    if (!s.missingOriginal) return;

    QDir().mkpath(QStringLiteral("cache/slide_placeholders"));
    const QString outPath = QStringLiteral("cache/slide_placeholders/placeholder_%1.jpg").arg(slideOneBased, 2, 10, QChar('0'));
    QImage scaled = img.scaled(1920, 1080, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    QPainter p(&scaled);
    QRadialGradient vig(scaled.width() * 0.5, scaled.height() * 0.5, scaled.width() * 0.65);
    vig.setColorAt(0.45, QColor(0, 0, 0, 0));
    vig.setColorAt(1.0, QColor(4, 6, 12, 165));
    p.fillRect(scaled.rect(), vig);
    p.end();
    scaled.save(outPath, "JPG", 88);
    s.resolvedUrl = QUrl::fromLocalFile(QFileInfo(outPath).absoluteFilePath()).toString();
    emit slideChanged();
}

bool StorySlidePlayer::loadJson(const QString &path) {
    return loadDeck(path, QString());
}

bool StorySlidePlayer::loadDeck(const QString &path, const QString &deckId) {
    QString resolvedJsonPath = path;
    if (!QFileInfo::exists(resolvedJsonPath)) {
        const QString altRoot = QStringLiteral(KOLKATA_DATA_DIR "/../") + path;
        if (QFileInfo::exists(altRoot)) {
            resolvedJsonPath = altRoot;
        } else {
            const QString altAssets = QStringLiteral(KOLKATA_ASSETS_DIR "/../") + path;
            if (QFileInfo::exists(altAssets)) {
                resolvedJsonPath = altAssets;
            }
        }
    }

    QFile f(resolvedJsonPath);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "[StorySlides] Failed to load" << path << "(resolved:" << resolvedJsonPath << ")";
        return false;
    }
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    QJsonArray arr;
    QString loadedTitle = root.value(QStringLiteral("title")).toString();

    if (!deckId.isEmpty() && root.value(QStringLiteral("decks")).isObject()) {
        const QJsonObject decks = root.value(QStringLiteral("decks")).toObject();
        const QJsonValue dv = decks.value(deckId);
        if (dv.isObject()) {
            const QJsonObject dobj = dv.toObject();
            arr = dobj.value(QStringLiteral("slides")).toArray();
            if (!dobj.value(QStringLiteral("title")).toString().isEmpty()) {
                loadedTitle = dobj.value(QStringLiteral("title")).toString();
            }
        } else if (dv.isArray()) {
            arr = dv.toArray();
        }
        if (arr.isEmpty()) {
            qWarning() << "[StorySlides] Deck" << deckId << "missing or empty in" << resolvedJsonPath;
            return false;
        }
    } else {
        arr = root.value(QStringLiteral("slides")).toArray();
    }

    m_deckId = deckId.isEmpty() ? root.value(QStringLiteral("deckId")).toString(QStringLiteral("default")) : deckId;
    m_deckTitle = loadedTitle;
    m_slides.clear();
    m_missingCount = 0;

    for (int i = 0; i < arr.size(); ++i) {
        const QJsonObject o = arr[i].toObject();
        Slide s;
        s.id = o.value(QStringLiteral("id")).toString();
        s.imagePath = o.value(QStringLiteral("image")).toString();
        s.speaker = o.value(QStringLiteral("speaker")).toString();
        s.caption = o.value(QStringLiteral("caption")).toString();
        s.bubbleLayout = o.value(QStringLiteral("bubbleLayout")).toString(QStringLiteral("bottom"));
        s.narration = o.value(QStringLiteral("narration")).toString();
        s.badgeText = o.value(QStringLiteral("badge")).toString();
        s.missionStep = o.value(QStringLiteral("missionStep")).toString();
        s.duration = static_cast<float>(o.value(QStringLiteral("duration")).toDouble(5.5));
        s.startRect = readRect(o.value(QStringLiteral("startRect")).toArray(), QRectF(0, 0, 1, 1));
        s.endRect = readRect(o.value(QStringLiteral("endRect")).toArray(), QRectF(0.04, 0.03, 0.92, 0.92));
        s.easing = o.value(QStringLiteral("easing")).toString(QStringLiteral("easeInOut"));
        s.transition = o.value(QStringLiteral("transition")).toString(QStringLiteral("crossfade"));
        s.soundCue = o.value(QStringLiteral("soundCue")).toString();
        s.flash = o.value(QStringLiteral("flash")).toBool(false);
        for (const QJsonValue &ef : o.value(QStringLiteral("effects")).toArray()) {
            s.effects.append(ef.toString());
        }

        QString diskPath = s.imagePath;
        if (!QFileInfo::exists(diskPath)) {
            const QString altPath = QStringLiteral(KOLKATA_DATA_DIR "/../") + s.imagePath;
            if (QFileInfo::exists(altPath)) {
                diskPath = altPath;
            } else {
                const QString altAssets = QStringLiteral(KOLKATA_ASSETS_DIR "/../") + s.imagePath;
                if (QFileInfo::exists(altAssets)) {
                    diskPath = altAssets;
                }
            }
        }
        if (QFileInfo::exists(diskPath)) {
            s.missingOriginal = false;
            s.resolvedUrl = QUrl::fromLocalFile(QFileInfo(diskPath).absoluteFilePath()).toString();
        } else {
            s.missingOriginal = true;
            m_missingCount++;
            qInfo() << "[StorySlides] Missing image:" << s.imagePath << "-> using 1920x1080 fallback placeholder";
            s.resolvedUrl = ensurePlaceholderImage(i, s);
        }
        m_slides.push_back(std::move(s));
    }

    qInfo() << "[StorySlides] Loaded deck" << m_deckId << "(" << m_slides.size() << "slides | missing originals:" << m_missingCount << ")";
    emit slideChanged();
    return !m_slides.empty();
}

void StorySlidePlayer::start(bool reduceMotion) {
    if (m_slides.empty()) {
        emit slidesFinished();
        return;
    }
    m_active = true;
    m_idx = 0;
    m_prevIdx = -1;
    m_slideElapsed = 0.0f;
    m_totalElapsed = 0.0f;
    m_skipHoldProgress = 0.0f;
    m_letterboxAmount = 1.0f;
    m_fpsSum = 0.0;
    m_fpsSamples = 0;

    if (!m_slides[0].soundCue.isEmpty()) {
        emit soundCueRequested(m_slides[0].soundCue);
    }
    evaluateCurrentSlide(reduceMotion);
    emit stateChanged();
    emit slideChanged();
}

void StorySlidePlayer::stop() {
    if (!m_active) return;
    if (m_fpsSamples > 0) {
        qInfo().nospace() << "[StorySlides] Completed | UI AvgFPS: "
                          << QString::number(m_fpsSum / m_fpsSamples, 'f', 1)
                          << " (" << m_fpsSamples << " samples)";
    }
    m_active = false;
    m_skipHoldProgress = 0.0f;
    emit stateChanged();
}

void StorySlidePlayer::nextSlide() {
    if (!m_active || m_slides.empty()) return;
    if (m_idx + 1 >= static_cast<int>(m_slides.size())) {
        stop();
        emit slidesFinished();
        return;
    }
    m_prevIdx = m_idx;
    m_idx++;
    m_slideElapsed = 0.0f;
    if (!m_slides[m_idx].soundCue.isEmpty()) {
        emit soundCueRequested(m_slides[m_idx].soundCue);
    }
    evaluateCurrentSlide(false);
    emit slideChanged();
    emit frameUpdated();
}

void StorySlidePlayer::jumpToSlide(int zeroBasedIndex) {
    if (!m_active || m_slides.empty()) return;
    const int clamped = std::clamp(zeroBasedIndex, 0, static_cast<int>(m_slides.size()) - 1);
    m_prevIdx = m_idx;
    m_idx = clamped;
    m_slideElapsed = 3.4f; // Land with full dialogue typed and fade settled
    if (!m_slides[m_idx].soundCue.isEmpty()) {
        emit soundCueRequested(m_slides[m_idx].soundCue);
    }
    evaluateCurrentSlide(false);
    emit slideChanged();
    emit frameUpdated();
}

void StorySlidePlayer::updateSkipHold(bool holdingSkip, float dt) {
    if (!m_active) return;
    if (holdingSkip) {
        m_skipHoldProgress = std::min(1.0f, m_skipHoldProgress + dt / 1.0f);
        if (m_skipHoldProgress >= 1.0f) {
            qInfo() << "[StorySlides] Skipped by user hold.";
            stop();
            emit slidesFinished();
        }
    } else {
        m_skipHoldProgress = std::max(0.0f, m_skipHoldProgress - dt * 2.5f);
    }
}

void StorySlidePlayer::tick(float dt, float currentFps, bool reduceMotion) {
    if (!m_active || m_slides.empty()) return;
    const float clampedDt = std::min(dt, 0.05f);

    if (currentFps > 1.0f) {
        m_fpsSum += currentFps;
        m_fpsSamples++;
    }

    m_slideElapsed += clampedDt;
    m_totalElapsed += clampedDt;

    const Slide &cur = m_slides[m_idx];
    if (m_slideElapsed >= cur.duration) {
        m_prevIdx = m_idx;
        m_idx++;
        m_slideElapsed = 0.0f;
        if (m_idx >= static_cast<int>(m_slides.size())) {
            stop();
            emit slidesFinished();
            return;
        }
        if (!m_slides[m_idx].soundCue.isEmpty()) {
            emit soundCueRequested(m_slides[m_idx].soundCue);
        }
        emit slideChanged();
    }

    evaluateCurrentSlide(reduceMotion);
    emit frameUpdated();
}

void StorySlidePlayer::evaluateCurrentSlide(bool reduceMotion) {
    const Slide &s = m_slides[m_idx];
    const float t = std::clamp(m_slideElapsed / std::max(0.1f, s.duration), 0.0f, 1.0f);
    const float et = ease(s.easing, t);

    // Ken Burns zoom/pan from startRect -> endRect
    const float rx = static_cast<float>(s.startRect.x() + (s.endRect.x() - s.startRect.x()) * et);
    const float ry = static_cast<float>(s.startRect.y() + (s.endRect.y() - s.startRect.y()) * et);
    const float rw = std::max(0.4f, static_cast<float>(s.startRect.width() + (s.endRect.width() - s.startRect.width()) * et));
    m_kbScale = 1.0f / rw;
    m_kbOffsetX = (0.5f - (rx + rw * 0.5f));
    m_kbOffsetY = (0.5f - (ry + rw * 0.5f));

    // 1.0 s crossfade or dip to black
    constexpr float kTransSec = 1.0f;
    if (s.transition == QLatin1String("dip_black")) {
        m_crossfadeAlpha = 1.0f;
        float dip = 0.0f;
        if (m_slideElapsed < kTransSec * 0.5f) {
            dip = 1.0f - (m_slideElapsed / (kTransSec * 0.5f));
        } else if (s.duration - m_slideElapsed < kTransSec * 0.5f) {
            dip = 1.0f - ((s.duration - m_slideElapsed) / (kTransSec * 0.5f));
        }
        m_dipBlackAlpha = std::clamp(dip, 0.0f, 1.0f);
    } else {
        m_crossfadeAlpha = (m_prevIdx >= 0) ? std::clamp(m_slideElapsed / kTransSec, 0.0f, 1.0f) : 1.0f;
        float endFade = (m_idx == static_cast<int>(m_slides.size()) - 1 && s.duration - m_slideElapsed < 0.8f)
                            ? (1.0f - (s.duration - m_slideElapsed) / 0.8f)
                            : 0.0f;
        m_dipBlackAlpha = (m_idx == 0 && m_slideElapsed < 0.4f) ? (1.0f - m_slideElapsed / 0.4f) : std::clamp(endFade, 0.0f, 1.0f);
    }

    // Typed caption (crisp readable pace inside comic beat)
    if (!s.caption.isEmpty()) {
        const int chars = static_cast<int>(std::clamp((m_slideElapsed - 0.15f) * 38.0f, 0.0f, static_cast<float>(s.caption.length())));
        m_typedCaption = s.caption.left(chars);
        float op = std::min(1.0f, std::max(0.0f, m_slideElapsed - 0.10f) * 3.5f);
        if (s.duration - m_slideElapsed < 0.45f) {
            op *= std::max(0.0f, (s.duration - m_slideElapsed) / 0.45f);
        }
        m_captionOpacity = std::clamp(op, 0.0f, 1.0f);
    } else {
        m_typedCaption.clear();
        m_captionOpacity = 0.0f;
    }

    // Effects (toned down when reduceMotion is active)
    const bool allowShake = !reduceMotion;
    m_flickerAlpha = (allowShake && s.effects.contains(QStringLiteral("flicker")))
                         ? (0.04f + 0.06f * std::abs(std::sin(m_totalElapsed * 17.0f)))
                         : 0.0f;
    m_flashAlpha = (allowShake && s.flash && m_slideElapsed > 0.2f && m_slideElapsed < 0.7f)
                       ? (std::sin(((m_slideElapsed - 0.2f) / 0.5f) * 3.14159f) * 0.55f)
                       : 0.0f;
    if (allowShake && s.effects.contains(QStringLiteral("shake"))) {
        m_shakeX = std::sin(m_totalElapsed * 29.0f) * 5.0f;
        m_shakeY = std::cos(m_totalElapsed * 23.0f) * 3.5f;
    } else {
        m_shakeX = 0.0f;
        m_shakeY = 0.0f;
    }
}

float StorySlidePlayer::ease(const QString &mode, float t) const {
    if (mode == QLatin1String("easeIn")) return t * t;
    if (mode == QLatin1String("easeOut")) return 1.0f - (1.0f - t) * (1.0f - t);
    if (mode == QLatin1String("easeInOut")) return t * t * (3.0f - 2.0f * t);
    return t;
}

QString StorySlidePlayer::currentImageUrl() const {
    if (m_idx >= 0 && m_idx < static_cast<int>(m_slides.size())) return m_slides[m_idx].resolvedUrl;
    return QString();
}

QString StorySlidePlayer::prevImageUrl() const {
    if (m_prevIdx >= 0 && m_prevIdx < static_cast<int>(m_slides.size())) return m_slides[m_prevIdx].resolvedUrl;
    return currentImageUrl();
}

QString StorySlidePlayer::speaker() const {
    if (m_idx >= 0 && m_idx < static_cast<int>(m_slides.size())) return m_slides[m_idx].speaker;
    return QString();
}

QString StorySlidePlayer::bubbleLayout() const {
    if (m_idx >= 0 && m_idx < static_cast<int>(m_slides.size())) return m_slides[m_idx].bubbleLayout;
    return QStringLiteral("bottom");
}

QString StorySlidePlayer::narration() const {
    if (m_idx >= 0 && m_idx < static_cast<int>(m_slides.size())) return m_slides[m_idx].narration;
    return QString();
}

QString StorySlidePlayer::badgeText() const {
    if (m_idx >= 0 && m_idx < static_cast<int>(m_slides.size())) return m_slides[m_idx].badgeText;
    return QString();
}

QString StorySlidePlayer::missionStep() const {
    if (m_idx >= 0 && m_idx < static_cast<int>(m_slides.size())) return m_slides[m_idx].missionStep;
    return QString();
}

bool StorySlidePlayer::fxDust() const {
    return m_idx >= 0 && m_idx < static_cast<int>(m_slides.size()) && m_slides[m_idx].effects.contains(QStringLiteral("dust"));
}

bool StorySlidePlayer::fxGrain() const {
    return m_idx >= 0 && m_idx < static_cast<int>(m_slides.size()) && m_slides[m_idx].effects.contains(QStringLiteral("grain"));
}

bool StorySlidePlayer::fxVignette() const {
    return m_idx >= 0 && m_idx < static_cast<int>(m_slides.size()) && m_slides[m_idx].effects.contains(QStringLiteral("vignette"));
}

QString StorySlidePlayer::briefingFallbackImageUrl() const {
    if (!m_slides.empty()) return m_slides.back().resolvedUrl;
    return QString();
}
