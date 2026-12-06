#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "emulator.h"
#include "prefs.h"
#include "updater.h"

#ifndef GLASSDS_VERSION
#define GLASSDS_VERSION "0.0.0"
#endif

int main(int argc, char *argv[]) {
    QCoreApplication::setAttribute(Qt::AA_UseDesktopOpenGL);  // contexte OpenGL « bureau » pour le rendu 3D du core
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName("GlassDS");
    QGuiApplication::setApplicationName("GlassDS");
    QGuiApplication::setApplicationVersion(QStringLiteral(GLASSDS_VERSION));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/resources/icon.png")));
    QQuickStyle::setStyle("Basic");

    QCommandLineParser parser;
    parser.setApplicationDescription("GlassDS - interface moderne pour émulateur Nintendo DS");
    parser.addHelpOption();
    parser.addPositionalArgument("rom", "ROM Nintendo DS à ouvrir (optionnel)");
    QCommandLineOption shot("screenshot", "Capture d'écran (test) puis quitter", "fichier");
    QCommandLineOption wait("screenshot-delay", "Délai avant capture (ms)", "ms", "2500");
    QCommandLineOption selftest("selftest", "Test automatique du moteur (développement)");
    parser.addOption(selftest);
    QCommandLineOption devActions("dev-actions", "Actions QML à enchaîner (développement), ex: layout,edit", "liste");
    QCommandLineOption devScale("dev-scale", "Résolution 3D 1..4 (développement)", "n");
    parser.addOption(devScale);
    QCommandLineOption devTheme("dev-theme", "Forcer un style (développement)", "n");
    parser.addOption(devActions);
    parser.addOption(devTheme);
    parser.addOption(shot);
    parser.addOption(wait);
    parser.process(app);

    QQmlApplicationEngine engine;
    engine.load(QUrl(QStringLiteral("qrc:/GlassDS/Main.qml")));
    if (engine.rootObjects().isEmpty()) return 1;

    if (Prefs::instance()->checkUpdates()) QTimer::singleShot(3000, [] { Updater::instance()->check(true); });

    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty()) QTimer::singleShot(0, [rom = args.first()] { Emulator::instance()->loadRom(rom); });

    if (parser.isSet(devScale)) Prefs::instance()->setScale3d(parser.value(devScale).toInt());
    if (parser.isSet(devTheme)) Prefs::instance()->setTheme(parser.value(devTheme).toInt());
    if (parser.isSet(devActions)) {
        const QStringList acts = parser.value(devActions).split(',');
        for (int i = 0; i < acts.size(); ++i)
            QTimer::singleShot(600 + 250 * i, [&engine, a = acts[i]] {
                QMetaObject::invokeMethod(engine.rootObjects().first(), "doAction", Q_ARG(QVariant, a));
            });
    }
    if (parser.isSet(selftest)) {
        Emulator *e = Emulator::instance();
        QTimer::singleShot(300, [e] {
            e->bindKey(4, 0x99, Qt::Key_J);  // A -> J
            const bool j = e->keyEvent(0x99, Qt::Key_J, true), oldX = e->keyEvent(0x2D, Qt::Key_X, true);
            const bool up = e->keyEvent(0, Qt::Key_Up, true);
            e->keyEvent(0x99, Qt::Key_J, false);
            e->keyEvent(0, Qt::Key_Up, false);
            qInfo().noquote() << "[selftest] touche J=" << j << " ancienne X=" << oldX << " flèche haut=" << up
                              << " étiquettes=" << e->keyLabels().join(",");
            e->resetKeys();
            qInfo().noquote() << "[selftest] après reset :" << e->keyLabels().join(",");
        });
        QObject::connect(Updater::instance(), &Updater::changed, [] { qInfo().noquote() << "[updater]" << Updater::instance()->message(); });
        QTimer::singleShot(200, [] { Updater::instance()->check(false); });
        QTimer::singleShot(1000, [e] { e->touch(0.5, 0.5, true); });
        QTimer::singleShot(1300, [e] { e->releaseTouch(); });
        QTimer::singleShot(1500, [e] { e->quickSave(); });
        QTimer::singleShot(2000, [e] { e->setSpeed(4); });
        QTimer::singleShot(2800, [e] { e->quickLoad(); e->setSpeed(1.5); });
        QTimer::singleShot(3300, [e] { e->setPaused(true); });
        QTimer::singleShot(3800, [e] { e->setPaused(false); });
        QTimer::singleShot(5000, [e, &app] {
            qInfo().noquote() << "[selftest]" << e->diagnostics();
            app.quit();
        });
        QObject::connect(e, &Emulator::diagnosticsChanged, [e] { qInfo().noquote() << "[diag]" << e->diagnostics(); });
        QObject::connect(e, &Emulator::toast, [](const QString &m) { qInfo().noquote() << "[toast]" << m; });
    }
    if (parser.isSet(shot)) {
        QTimer::singleShot(parser.value(wait).toInt(), [&engine, &app, file = parser.value(shot)] {
            auto *w = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
            if (w) w->grabWindow().save(file);
            app.quit();
        });
    }
    return app.exec();
}
