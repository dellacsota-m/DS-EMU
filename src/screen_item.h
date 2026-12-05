#pragma once
#include <QQuickItem>
#include <QtQml/qqmlregistration.h>

// Affiche UN des deux écrans de la DS (0 = haut, 1 = bas), à n'importe quelle taille.
class ScreenItem : public QQuickItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int screen READ screen WRITE setScreen NOTIFY screenChanged)
    Q_PROPERTY(QSize sourceSize READ sourceSize NOTIFY sourceSizeChanged)  // taille réelle d'un écran (ex. 256x192, 768x576)
    Q_PROPERTY(int filterMode READ filterMode WRITE setFilterMode NOTIFY filterModeChanged)  // 0 net, 1 lisse, 2 pixels
public:
    explicit ScreenItem(QQuickItem *parent = nullptr);
    int screen() const { return m_screen; }
    int filterMode() const { return m_filter; }
    QSize sourceSize() const { return m_srcSize; }
    void setScreen(int s);
    void setFilterMode(int f);

signals:
    void screenChanged();
    void filterModeChanged();
    void sourceSizeChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    QSize m_srcSize;
    int m_screen = 0;
    int m_filter = 0;
    quint64 m_lastSerial = ~quint64(0);
    int m_lastK = -1, m_lastFilter = -1, m_lastScreen = -1;
};
