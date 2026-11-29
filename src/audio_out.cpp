#include "audio_out.h"

#include <QMutexLocker>
#include <algorithm>
#include <cmath>
#include <cstring>

AudioOut::AudioOut(QObject *parent) : QIODevice(parent) {
    m_ring.assign(size_t(kRate) * 2 * 3 / 10, 0);  // 0,3 s
    open(QIODevice::ReadOnly);
}

void AudioOut::clear() {
    QMutexLocker l(&m_mutex);
    m_head = m_size = 0;
    m_pos = 0.0;
}

void AudioOut::push(const int16_t *in, size_t frames, double inRate, double speed) {
    if (frames == 0 || inRate < 1.0) return;
    const double step = inRate * std::max(0.1, speed) / kRate;
    std::vector<int16_t> out;
    out.reserve(size_t(double(frames) / step) * 2 + 8);

    double t = m_pos;
    for (;;) {
        const long i = long(std::floor(t));
        if (i + 1 >= long(frames)) break;
        const double frac = t - double(i);
        for (int c = 0; c < 2; ++c) {
            const double s0 = (i < 0) ? m_prev[c] : in[size_t(i) * 2 + c];
            const double s1 = in[size_t(i + 1) * 2 + c];
            out.push_back(int16_t(s0 + (s1 - s0) * frac));
        }
        t += step;
    }
    m_pos = t - double(frames);
    m_prev[0] = in[(frames - 1) * 2];
    m_prev[1] = in[(frames - 1) * 2 + 1];

    QMutexLocker l(&m_mutex);
    const size_t cap = m_ring.size();
    size_t n = out.size();
    if (n > cap) {  // énorme lot : ne garder que la fin
        out.erase(out.begin(), out.begin() + long(n - cap));
        n = cap;
    }
    if (m_size + n > cap) {  // trop de retard : on jette le plus ancien
        const size_t drop = ((m_size + n - cap) + 1) & ~size_t(1);
        m_head = (m_head + drop) % cap;
        m_size -= std::min(drop, m_size);
    }
    for (size_t k = 0; k < n; ++k) m_ring[(m_head + m_size + k) % cap] = out[k];
    m_size += n;
}

qint64 AudioOut::readData(char *data, qint64 maxlen) {
    const qint64 wanted = (maxlen / 2) & ~qint64(1);  // échantillons
    auto *dst = reinterpret_cast<int16_t *>(data);
    QMutexLocker l(&m_mutex);
    const size_t cap = m_ring.size();
    const size_t take = std::min(size_t(wanted), m_size);
    for (size_t k = 0; k < take; ++k) dst[k] = m_ring[(m_head + k) % cap];
    m_head = (m_head + take) % cap;
    m_size -= take;
    if (size_t(wanted) > take) std::memset(dst + take, 0, (size_t(wanted) - take) * 2);  // silence si sous-alimenté
    return wanted * 2;
}
