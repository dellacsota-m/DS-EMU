#include "screen_item.h"

#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSGTexture>
#include <cmath>

#include "emulator.h"

ScreenItem::ScreenItem(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    connect(Emulator::instance(), &Emulator::frameReady, this, [this] {
        const QSize sz = Emulator::instance()->screenSize();
        if (sz != m_srcSize) {
            m_srcSize = sz;
            emit sourceSizeChanged();
        }
        update();
    });
}

void ScreenItem::setScreen(int s) {
    if (m_screen == s) return;
    m_screen = s;
    emit screenChanged();
    update();
}
void ScreenItem::setFilterMode(int f) {
    if (m_filter == f) return;
    m_filter = f;
    emit filterModeChanged();
    update();
}

QSGNode *ScreenItem::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    auto *node = static_cast<QSGSimpleTextureNode *>(old);
    if (!node) {
        node = new QSGSimpleTextureNode;
        node->setOwnsTexture(true);
    }
    node->setRect(boundingRect());
    if (!window()) return node;

    Emulator *emu = Emulator::instance();
    const quint64 serial = emu->frameSerial();
    const qreal dpr = window()->devicePixelRatio();

    // « Net » (sharp bilinear) : on agrandit d'abord par un facteur entier (pixels nets),
    // puis la carte graphique lisse le reste. Plus l'écran est grand, plus le facteur est élevé.
    int k = 1;
    if (m_filter == 0) k = qBound(1, int(std::ceil(width() * dpr / 256.0)), 4);

    if (node->texture() && serial == m_lastSerial && k == m_lastK && m_filter == m_lastFilter &&
        m_screen == m_lastScreen) {
        return node;
    }

    QImage img = emu->screenImage(m_screen);
    if (img.isNull()) {
        img = QImage(256, 192, QImage::Format_RGB32);
        img.fill(Qt::black);
    }
    if (k > 1) img = img.scaled(img.size() * k, Qt::IgnoreAspectRatio, Qt::FastTransformation);

    QSGTexture *tex = window()->createTextureFromImage(img, QQuickWindow::TextureIsOpaque);
    node->setTexture(tex);
    node->setFiltering(m_filter == 2 ? QSGTexture::Nearest : QSGTexture::Linear);
    m_lastSerial = serial;
    m_lastK = k;
    m_lastFilter = m_filter;
    m_lastScreen = m_screen;
    return node;
}
