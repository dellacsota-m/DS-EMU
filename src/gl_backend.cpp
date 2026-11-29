#include "gl_backend.h"

#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <algorithm>
#include <cstring>

#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8 0x88F0
#endif
#ifndef GL_DEPTH_STENCIL_ATTACHMENT
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#endif
#ifndef GL_RGBA8
#define GL_RGBA8 0x8058
#endif

GlBackend::~GlBackend() { destroy(); }

void GlBackend::prepareSurface() {
    if (m_surface) return;
    QSurfaceFormat fmt;
    fmt.setRenderableType(QSurfaceFormat::OpenGL);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    fmt.setVersion(3, 3);
    fmt.setDepthBufferSize(24);
    fmt.setStencilBufferSize(8);
    m_surface = new QOffscreenSurface;  // volontairement conservée jusqu'à la fin du programme
    m_surface->setFormat(fmt);
    m_surface->create();
}

bool GlBackend::create(unsigned width, unsigned height, bool depth, bool stencil, QString *error) {
    Q_UNUSED(depth);
    Q_UNUSED(stencil);
    destroy();
    if (!m_surface || !m_surface->isValid()) {
        if (error) *error = QStringLiteral("Surface OpenGL indisponible.");
        return false;
    }
    m_ctx = new QOpenGLContext;
    m_ctx->setFormat(m_surface->format());
    if (!m_ctx->create() || !m_ctx->makeCurrent(m_surface)) {
        if (error) *error = QStringLiteral("Impossible de créer un contexte OpenGL 3.3 (pilote graphique ?).");
        delete m_ctx;
        m_ctx = nullptr;
        return false;
    }
    m_f = new QOpenGLFunctions;
    m_f->initializeOpenGLFunctions();

    m_w = std::max(16u, width);
    m_h = std::max(16u, height);
    m_f->glGenTextures(1, &m_tex);
    m_f->glBindTexture(GL_TEXTURE_2D, m_tex);
    m_f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, GLsizei(m_w), GLsizei(m_h), 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    m_f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    m_f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    m_f->glGenRenderbuffers(1, &m_rb);
    m_f->glBindRenderbuffer(GL_RENDERBUFFER, m_rb);
    m_f->glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, GLsizei(m_w), GLsizei(m_h));
    m_f->glGenFramebuffers(1, &m_fbo);
    m_f->glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    m_f->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_tex, 0);
    m_f->glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_rb);
    if (m_f->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        if (error) *error = QStringLiteral("Tampon d'image OpenGL incomplet.");
        destroy();
        return false;
    }
    return true;
}

void GlBackend::destroy() {
    if (m_ctx && m_f && m_ctx->makeCurrent(m_surface)) {
        if (m_fbo) m_f->glDeleteFramebuffers(1, &m_fbo);
        if (m_rb) m_f->glDeleteRenderbuffers(1, &m_rb);
        if (m_tex) m_f->glDeleteTextures(1, &m_tex);
        m_ctx->doneCurrent();
    }
    m_fbo = m_rb = m_tex = 0;
    delete m_f;
    m_f = nullptr;
    delete m_ctx;
    m_ctx = nullptr;
}

void *GlBackend::procAddress(const char *name) const {
    return m_ctx ? reinterpret_cast<void *>(m_ctx->getProcAddress(name)) : nullptr;
}

QImage GlBackend::readback(unsigned w, unsigned h, bool bottomLeftOrigin) {
    if (!m_ctx || !m_f || w == 0 || h == 0) return {};
    w = std::min(w, m_w);
    h = std::min(h, m_h);
    QImage img(int(w), int(h), QImage::Format_RGBX8888);
    m_f->glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    m_f->glPixelStorei(GL_PACK_ALIGNMENT, 1);
    m_f->glReadPixels(0, 0, GLsizei(w), GLsizei(h), GL_RGBA, GL_UNSIGNED_BYTE, img.bits());
    if (bottomLeftOrigin) {  // OpenGL lit de bas en haut : on retourne l'image
        const int stride = int(img.bytesPerLine());
        uchar *p = img.bits();
        for (int y = 0; y < int(h) / 2; ++y) std::swap_ranges(p + y * stride, p + (y + 1) * stride, p + (int(h) - 1 - y) * stride);
    }
    return img;
}
