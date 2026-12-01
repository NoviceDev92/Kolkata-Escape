#pragma once

#include <QColor>
#include <QImage>
#include <QObject>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <vector>

class StorySlidePlayer : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(int slideIndex READ slideIndex NOTIFY slideChanged)
    Q_PROPERTY(int slideCount READ slideCount NOTIFY slideChanged)
    Q_PROPERTY(QString currentImageUrl READ currentImageUrl NOTIFY slideChanged)
    Q_PROPERTY(QString prevImageUrl READ prevImageUrl NOTIFY slideChanged)
    Q_PROPERTY(float crossfadeAlpha READ crossfadeAlpha NOTIFY frameUpdated)
    Q_PROPERTY(float dipBlackAlpha READ dipBlackAlpha NOTIFY frameUpdated)

    // Ken Burns normalized image transform
    Q_PROPERTY(float kbScale READ kbScale NOTIFY frameUpdated)
    Q_PROPERTY(float kbOffsetX READ kbOffsetX NOTIFY frameUpdated)
    Q_PROPERTY(float kbOffsetY READ kbOffsetY NOTIFY frameUpdated)

    // Captions & Speaker
    Q_PROPERTY(QString speaker READ speaker NOTIFY slideChanged)
    Q_PROPERTY(QString typedCaption READ typedCaption NOTIFY frameUpdated)
    Q_PROPERTY(float captionOpacity READ captionOpacity NOTIFY frameUpdated)
    Q_PROPERTY(QString deckId READ deckId NOTIFY slideChanged)
    Q_PROPERTY(QString deckTitle READ deckTitle NOTIFY slideChanged)
    Q_PROPERTY(QString bubbleLayout READ bubbleLayout NOTIFY slideChanged)
    Q_PROPERTY(QString narration READ narration NOTIFY slideChanged)
    Q_PROPERTY(QString badgeText READ badgeText NOTIFY slideChanged)
    Q_PROPERTY(QString missionStep READ missionStep NOTIFY slideChanged)
    Q_PROPERTY(int missingCount READ missingImageCount NOTIFY slideChanged)

    // Effects
    Q_PROPERTY(bool fxDust READ fxDust NOTIFY slideChanged)
    Q_PROPERTY(bool fxGrain READ fxGrain NOTIFY slideChanged)
    Q_PROPERTY(bool fxVignette READ fxVignette NOTIFY slideChanged)
    Q_PROPERTY(float flickerAlpha READ flickerAlpha NOTIFY frameUpdated)
    Q_PROPERTY(float flashAlpha READ flashAlpha NOTIFY frameUpdated)
    Q_PROPERTY(float shakeX READ shakeX NOTIFY frameUpdated)
    Q_PROPERTY(float shakeY READ shakeY NOTIFY frameUpdated)
    Q_PROPERTY(float letterboxAmount READ letterboxAmount NOTIFY frameUpdated)
    Q_PROPERTY(bool showSkipHint READ showSkipHint NOTIFY frameUpdated)
    Q_PROPERTY(float skipHoldProgress READ skipHoldProgress NOTIFY frameUpdated)
    Q_PROPERTY(float elapsed READ elapsed NOTIFY frameUpdated)
    Q_PROPERTY(QString briefingFallbackImageUrl READ briefingFallbackImageUrl CONSTANT)

public:
    struct Slide {
        QString id;
        QString imagePath;
        QString resolvedUrl;
        bool missingOriginal = false;
        QString speaker;
        QString caption;
        QString bubbleLayout = QStringLiteral("bottom");
        QString narration;
        QString badgeText;
        QString missionStep;
        float duration = 5.5f;
        QRectF startRect{0.0, 0.0, 1.0, 1.0};
        QRectF endRect{0.04, 0.03, 0.92, 0.92};
        QString easing = QStringLiteral("easeInOut");
        QString transition = QStringLiteral("crossfade");
        QStringList effects;
        QString soundCue;
        bool flash = false;
    };

    explicit StorySlidePlayer(QObject *parent = nullptr);

    Q_INVOKABLE bool loadJson(const QString &path);
    Q_INVOKABLE bool loadDeck(const QString &path, const QString &deckId = QString());
    Q_INVOKABLE void start(bool reduceMotion = false);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void tick(float dt, float currentFps, bool reduceMotion);
    Q_INVOKABLE void updateSkipHold(bool holdingSkip, float dt);
    Q_INVOKABLE void nextSlide();
    Q_INVOKABLE void jumpToSlide(int zeroBasedIndex);
    Q_INVOKABLE void registerGrabbedFallback(int slideOneBased, const QImage &img);

    bool active() const { return m_active; }
    int slideIndex() const { return m_idx; }
    int slideCount() const { return static_cast<int>(m_slides.size()); }
    QString currentImageUrl() const;
    QString prevImageUrl() const;
    float crossfadeAlpha() const { return m_crossfadeAlpha; }
    float dipBlackAlpha() const { return m_dipBlackAlpha; }

    float kbScale() const { return m_kbScale; }
    float kbOffsetX() const { return m_kbOffsetX; }
    float kbOffsetY() const { return m_kbOffsetY; }

    QString speaker() const;
    QString typedCaption() const { return m_typedCaption; }
    float captionOpacity() const { return m_captionOpacity; }
    QString deckId() const { return m_deckId; }
    QString deckTitle() const { return m_deckTitle; }
    QString bubbleLayout() const;
    QString narration() const;
    QString badgeText() const;
    QString missionStep() const;

    bool fxDust() const;
    bool fxGrain() const;
    bool fxVignette() const;
    float flickerAlpha() const { return m_flickerAlpha; }
    float flashAlpha() const { return m_flashAlpha; }
    float shakeX() const { return m_shakeX; }
    float shakeY() const { return m_shakeY; }
    float letterboxAmount() const { return m_letterboxAmount; }
    bool showSkipHint() const { return m_active && m_totalElapsed >= 2.0f; }
    float skipHoldProgress() const { return m_skipHoldProgress; }
    float elapsed() const { return m_totalElapsed; }
    QString briefingFallbackImageUrl() const;

    const std::vector<Slide> &slides() const { return m_slides; }
    int missingImageCount() const { return m_missingCount; }

signals:
    void stateChanged();
    void slideChanged();
    void frameUpdated();
    void soundCueRequested(const QString &cueName);
    void slidesFinished();

private:
    QString ensurePlaceholderImage(int index, const Slide &s);
    float ease(const QString &mode, float t) const;
    void evaluateCurrentSlide(bool reduceMotion);

    std::vector<Slide> m_slides;
    QString m_deckId;
    QString m_deckTitle;
    int m_missingCount = 0;
    bool m_active = false;
    int m_idx = 0;
    int m_prevIdx = -1;
    float m_slideElapsed = 0.0f;
    float m_totalElapsed = 0.0f;

    float m_crossfadeAlpha = 1.0f;
    float m_dipBlackAlpha = 0.0f;
    float m_kbScale = 1.0f;
    float m_kbOffsetX = 0.0f;
    float m_kbOffsetY = 0.0f;
    QString m_typedCaption;
    float m_captionOpacity = 0.0f;
    float m_flickerAlpha = 0.0f;
    float m_flashAlpha = 0.0f;
    float m_shakeX = 0.0f;
    float m_shakeY = 0.0f;
    float m_letterboxAmount = 1.0f;
    float m_skipHoldProgress = 0.0f;

    double m_fpsSum = 0.0;
    int m_fpsSamples = 0;
};
