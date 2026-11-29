#pragma once
// Contexte OpenGL « hors écran » pour les cores qui rendent la 3D en OpenGL (résolution interne x2, x3...).
// Le core dessine dans un FBO ; chaque image est relue (glReadPixels) puis suit le même chemin que le rendu logiciel.
#include <QImage>
#include <QString>
#include <cstdint>

class QOffscreenSurface;
class QOpenGLContext;
class QOpenGLFunctions;

class GlBackend {
public:
    GlBackend() = default;
    ~GlBackend();

    void prepareSurface();  // thread GUI uniquement (avant de lancer le jeu)
    bool hasSurface() const { return m_surface != nullptr; }

    // thread d'émulation
    bool create(unsigned width, unsigned height, bool depth, bool stencil, QString *error);
    void destroy();
    bool isCreated() const { return m_ctx != nullptr; }
    uintptr_t currentFbo() const { return m_fbo; }
    void *procAddress(const char *name) const;
    QImage readback(unsigned w, unsigned h, bool bottomLeftOrigin);

private:
    QOffscreenSurface *m_surface = nullptr;
    QOpenGLContext *m_ctx = nullptr;
    QOpenGLFunctions *m_f = nullptr;
    unsigned m_fbo = 0, m_tex = 0, m_rb = 0;
    unsigned m_w = 0, m_h = 0;
};
