#include "RaceAudioManager.h"
#include "AudioManager.h"

#ifdef ENABLE_RACE_AUDIO
#include <QAudioFormat>
#include <QAudioSink>
#include <QBuffer>
#include <QMediaDevices>
#include <QAudioDevice>
#endif

#include <algorithm>
#include <cmath>
#include <vector>

namespace race {

struct RaceAudioManager::Impl {
#ifdef ENABLE_RACE_AUDIO
    QAudioFormat format;
    QAudioSink *sfxSink = nullptr;
    QBuffer sfxBuffer;
    QByteArray sfxBytes;
    bool audioReady = false;
#endif
};

RaceAudioManager::RaceAudioManager(QObject *parent)
    : QObject(parent)
    , m_impl(new Impl()) {
#ifdef ENABLE_RACE_AUDIO
    const QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (!dev.isNull()) {
        m_impl->format.setSampleRate(22050);
        m_impl->format.setChannelCount(1);
        m_impl->format.setSampleFormat(QAudioFormat::Int16);
        if (dev.isFormatSupported(m_impl->format)) {
            m_impl->sfxSink = new QAudioSink(dev, m_impl->format, this);
            m_impl->sfxSink->setVolume(0.35);
            m_impl->audioReady = true;
        }
    }
#endif
}

RaceAudioManager::~RaceAudioManager() {
    stopAll();
    delete m_impl;
}

void RaceAudioManager::setEnabled(bool enabled) {
    m_enabled = enabled;
    if (!m_enabled) stopAll();
}

void RaceAudioManager::stopAll() {
#ifdef ENABLE_RACE_AUDIO
    if (m_impl && m_impl->sfxSink) {
        m_impl->sfxSink->stop();
    }
#endif
    if (AudioManager::instance()) {
        AudioManager::instance()->stopVehicleAudio();
    }
}

void RaceAudioManager::playTone(float freqHz, int durationMs, float amplitude) {
#ifdef ENABLE_RACE_AUDIO
    if (!m_enabled || !m_impl || !m_impl->audioReady || !m_impl->sfxSink) return;
    const int rate = 22050;
    const int samples = (rate * durationMs) / 1000;
    m_impl->sfxBytes.resize(samples * 2);
    qint16 *dst = reinterpret_cast<qint16 *>(m_impl->sfxBytes.data());
    const float amp = std::clamp(amplitude, 0.05f, 0.85f) * 28000.0f;
    for (int i = 0; i < samples; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(rate);
        const float env = 1.0f - (static_cast<float>(i) / static_cast<float>(samples));
        dst[i] = static_cast<qint16>(std::sin(2.0f * 3.14159265f * freqHz * t) * amp * env);
    }
    m_impl->sfxSink->stop();
    m_impl->sfxBuffer.close();
    m_impl->sfxBuffer.setData(m_impl->sfxBytes);
    m_impl->sfxBuffer.open(QIODevice::ReadOnly);
    m_impl->sfxSink->start(&m_impl->sfxBuffer);
#else
    Q_UNUSED(freqHz);
    Q_UNUSED(durationMs);
    Q_UNUSED(amplitude);
#endif
}

void RaceAudioManager::playCountdownBeep(bool isGo) {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(isGo ? QStringLiteral("countdown_go") : QStringLiteral("countdown_beep"));
        return;
    }
    playTone(isGo ? 880.0f : 440.0f, isGo ? 320 : 160, isGo ? 0.55f : 0.40f);
}

void RaceAudioManager::playCollisionHit(float intensity01) {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("crash_traffic"), intensity01);
        return;
    }
    playTone(95.0f + intensity01 * 50.0f, 110, 0.25f + intensity01 * 0.4f);
}

void RaceAudioManager::playNitroBurst() {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("nitro_burst"));
        return;
    }
    playTone(620.0f, 140, 0.30f);
}

void RaceAudioManager::playCoinPickup() {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("coin_pickup"));
        return;
    }
    playTone(1318.5f, 65, 0.24f);
}

void RaceAudioManager::playPurchaseSuccess() {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("purchase_success"));
        return;
    }
    playTone(987.8f, 110, 0.30f);
}

void RaceAudioManager::playEmpPulse() {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("emp_pulse"));
        return;
    }
    playTone(220.0f, 240, 0.45f);
}

void RaceAudioManager::playEmpCounter() {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("emp_counter"));
        return;
    }
    playTone(784.0f, 120, 0.32f);
}

void RaceAudioManager::playInsufficientCoins() {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("insufficient_coins"));
        return;
    }
    playTone(185.0f, 90, 0.22f);
}

void RaceAudioManager::playFinishFanfare() {
    if (AudioManager::instance()) {
        AudioManager::instance()->playSound(QStringLiteral("race_finish"));
        return;
    }
    playTone(1046.5f, 450, 0.60f);
}

void RaceAudioManager::updateEngineFeedback(float p1Rpm, float p2Rpm, bool p1Nitro, bool p2Nitro) {
    Q_UNUSED(p1Rpm);
    Q_UNUSED(p2Rpm);
    Q_UNUSED(p1Nitro);
    Q_UNUSED(p2Nitro);
}

} // namespace race
