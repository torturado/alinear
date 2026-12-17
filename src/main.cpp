#include <LayerShellQt/Window>
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickView>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

static void connectGuides(Backend &backend, QQmlApplicationEngine &engine) {
    QObject::connect(&backend, &Backend::showGuides, &engine, [&backend, &engine] {
        int opened = 0;
        for (auto *screen : qGuiApp->screens()) {
            const bool fixed = screen->name() == backend.target();
            if (!fixed && screen->name() != backend.reference())
                continue;
            auto *view = new QQuickView(&engine, nullptr);
            view->setScreen(screen);
            view->setFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
            view->setGeometry(screen->geometry());
            view->setResizeMode(QQuickView::SizeRootObjectToView);
            view->setInitialProperties({{"fixed", fixed}});
            view->setSource(QUrl("qrc:/Guide.qml"));
            if (view->status() != QQuickView::Ready) {
                delete view;
                break;
            }
            QObject::connect(&backend, &Backend::hideGuides, view, [view] {
                view->hide();
                view->deleteLater();
            });
            QObject::connect(view, &QWindow::visibleChanged, view, [&backend](bool visible) {
                if (!visible && backend.phase() == Backend::Guiding)
                    backend.cancel();
            }, Qt::QueuedConnection);
            if (QGuiApplication::platformName().startsWith("wayland")) {
                using Layer = LayerShellQt::Window;
                auto *layer = Layer::get(view);
                layer->setScope("alinear");
                layer->setScreen(screen);
                layer->setLayer(Layer::LayerOverlay);
                layer->setAnchors({Layer::AnchorTop, Layer::AnchorBottom, Layer::AnchorLeft, Layer::AnchorRight});
                layer->setExclusiveZone(-1);
                layer->setKeyboardInteractivity(fixed ? Layer::KeyboardInteractivityNone
                                                       : Layer::KeyboardInteractivityExclusive);
                view->show();
            } else {
                view->showFullScreen();
            }
            ++opened;
        }
        if (opened != 2)
            backend.guideFailed();
    });
}

int main(int argc, char *argv[]) {
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    app.setApplicationName("alinear");
    app.setApplicationVersion("0.1.0");
    QCommandLineParser parser;
    parser.setApplicationDescription("Align monitors with on-screen guides.");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOption({"restore", "Restore the saved XDG login layout without opening a window."});
    parser.process(app);
    if (app.platformName() == "offscreen" && !qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT")) {
        qCritical("Alinear requires a graphical desktop.");
        return 1;
    }

    // Matches the window to alinear.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("alinear");
    if (parser.isSet("restore"))
        return LayoutStore::restoreAtLogin();
    app.setWindowIcon(QIcon::fromTheme("alinear", QIcon(":/alinear.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    connectGuides(backend, engine);
    engine.rootContext()->setContextProperty("phaseIds", QVariantMap{
        {"idle", Backend::Idle}, {"guiding", Backend::Guiding}, {"preview", Backend::Preview},
        {"applying", Backend::Applying}, {"confirming", Backend::Confirming}, {"reverting", Backend::Reverting}});
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
