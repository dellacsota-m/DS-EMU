#pragma once
// Tampon audio : le thread d'émulation y dépose le son du core (rééchantillonné en 48 kHz,
// avec changement de hauteur selon la vitesse), la carte son vient le lire.
#include <QIODevice>
#include <QMutex>
#include <cstdint>
#include <vector>

class AudioOut : public QIODevice {
public:
    static constexpr int kRate = 48000;
    explicit AudioOut(QObject *parent = nullptr);

    // frames : échantillons stéréo entrelacés (L,R) fournis par le core
    void push(const int16_t *frames, size_t count, double inRate, double speed);
    void clear();

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return (1 << 20) + QIODevice::bytesAvailable(); }

protected:
    qint64 readData(char *data, qint64 maxlen) override;
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    QMutex m_mutex;
    std::vector<int16_t> m_ring;
    size_t m_head = 0, m_size = 0;  // en échantillons (2 par image)
    double m_pos = 0.0;
    int16_t m_prev[2] = {0, 0};
};
