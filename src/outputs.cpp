#include "outputs.h"
#include "wayland.h"

#include <QGuiApplication>
#include <QScreen>
#include <QStandardPaths>

static WaylandOutputs::Positions positions(const Layout &layout) {
    WaylandOutputs::Positions result;
    for (auto it = layout.begin(); it != layout.end(); ++it)
        result.insert(it.key(), it->topLeft());
    return result;
}

Outputs::Outputs() {
    for (QScreen *screen : qGuiApp->screens())
        watch(screen);
    connect(qGuiApp, &QGuiApplication::screenAdded, this, [this](QScreen *screen) {
        watch(screen);
        check();
    });
    connect(qGuiApp, &QGuiApplication::screenRemoved, this, &Outputs::check);

    if (QGuiApplication::platformName().startsWith("wayland")) {
        m_wayland = new WaylandOutputs(this);
        connect(m_wayland, &WaylandOutputs::changed, this, &Outputs::check);
        connect(m_wayland, &WaylandOutputs::finished, this, &Outputs::complete);
    } else {
        connect(&m_xrandr, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
            complete(status == QProcess::NormalExit && code == 0);
        });
        connect(&m_xrandr, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                complete(false);
        });
    }
    m_timeout.setSingleShot(true);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        if (m_xrandr.state() != QProcess::NotRunning) {
            m_xrandr.kill();
            return; // finished() handles the failed process before allowing retries.
        }
        complete(false);
    });
}

void Outputs::watch(QScreen *screen) {
    connect(screen, &QScreen::geometryChanged, this, &Outputs::check);
}

Layout Outputs::current() {
    Layout layout;
    for (QScreen *screen : qGuiApp->screens()) {
        auto rect = screen->geometry();
        // XRandR uses framebuffer pixels. Wayland advertises logical geometry
        // after rotation and fractional scaling through xdg-output.
        if (QGuiApplication::platformName() == "xcb")
            rect.setSize(rect.size() * screen->devicePixelRatio());
        layout.insert(screen->name(), rect);
    }
    return layout;
}

void Outputs::normalize(Layout &layout) {
    if (QGuiApplication::platformName() != "xcb")
        return;
    QRect bounds;
    for (const QRect &rect : std::as_const(layout))
        bounds |= rect;
    for (QRect &rect : layout)
        rect.translate(-bounds.topLeft());
}

bool Outputs::matches(const Layout &layout) const {
    return current() == layout && (!m_wayland || m_wayland->matches(positions(layout)));
}

QString Outputs::problem() const {
    if (m_wayland) {
        if (!m_wayland->supported())
            return tr("This compositor does not support wlr-output-management.");
    } else if (QGuiApplication::platformName() != "xcb" || !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")) {
        return tr("Use a native Wayland or X11 session.");
    } else if (QStandardPaths::findExecutable("xrandr").isEmpty()) {
        return tr("Install xrandr to adjust monitors on X11.");
    }

    const Layout layout = current();
    if (layout.size() < 2)
        return tr("Connect a second monitor and extend your desktop.");
    if (layout.size() != qGuiApp->screens().size() || layout.contains("") || !matches(layout))
        return tr("Cannot match monitors to desktop coordinates.");
    for (auto it = layout.begin(); it != layout.end(); ++it) {
        for (auto other = layout.begin(); other != it; ++other) {
            if (it->intersects(*other))
                return tr("Turn off mirroring or overlapping displays first.");
        }
    }
    return {};
}

void Outputs::apply(const Layout &from, const Layout &to) {
    if (!matches(from) || from.keys() != to.keys() || !problem().isEmpty()) {
        emit finished(false);
        return;
    }
    m_expected = to;
    m_accepted = false;
    m_timeout.start(5000);
    if (m_wayland) {
        m_wayland->apply(positions(to));
    } else {
        QStringList args;
        for (auto it = to.begin(); it != to.end(); ++it)
            args << "--output" << it.key() << "--pos" << QString("%1x%2").arg(it->x()).arg(it->y());
        m_xrandr.start("xrandr", args);
    }
}

// A successful request and the corresponding desktop geometry notifications
// can arrive in either order. Only acknowledge the new layout after both.
void Outputs::complete(bool success) {
    if (m_expected.isEmpty())
        return;
    if (!success) {
        m_timeout.stop();
        m_expected.clear();
        emit finished(false);
        return;
    }
    m_accepted = true;
    check();
}

void Outputs::check() {
    if (m_expected.isEmpty()) {
        emit changed();
    } else if (m_accepted && matches(m_expected)) {
        m_timeout.stop();
        m_expected.clear();
        emit finished(true);
    }
}
