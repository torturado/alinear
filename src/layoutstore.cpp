#include "layoutstore.h"

#include <LayerShellQt/Window>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QQuickWindow>
#include <QSaveFile>
#include <QScreen>
#include <QSet>
#include <QStandardPaths>
#include <climits>
#include <memory>
#include <optional>

namespace {

// Ask Omarchy for the same physical identities its display panel uses. A dock
// can change the connector name, and identical panels can have the same EDID.
constexpr auto monitorQuery = R"lua(
if not (o and o.monitor_settings and o.workspaces and omarchy_monitor_panel_settings ~= false) then
    return "unsupported"
end
local ids = o.workspaces.identities()
local rows = {}
for _, m in ipairs(hl.get_monitors()) do
    if not m.is_mirror then
        local id = ids[m.name]
        if not id or id:find("%c") or m.name:find("%c") then return "invalid" end
        table.insert(rows, table.concat({m.name, m.x, m.y, id}, "\t"))
    end
end
return table.concat(rows, "\n"))lua";

QByteArray omarchySettings(const QByteArray &previous, const Layout &layout, QByteArray reply) {
    if (reply.endsWith('\n'))
        reply.chop(1);
    QMap<QByteArray, QByteArray> positions;
    Layout unmatched = layout;
    for (const auto &row : reply.split('\n')) {
        const auto fields = row.split('\t');
        if (fields.size() != 4 || fields.last().isEmpty() || positions.contains(fields.last()))
            return {};
        const QRect rect = unmatched.take(QString::fromUtf8(fields.first()));
        if (!rect.isValid() || fields[1] != QByteArray::number(rect.x()) || fields[2] != QByteArray::number(rect.y()))
            return {};
        positions.insert(fields.last(), fields[1] + "x" + fields[2]);
    }
    if (!unmatched.isEmpty())
        return {};

    // Both Omarchy formats keep position second and identity last. Leave
    // resolution, scale, optional transform and unrelated monitors intact.
    auto rows = previous.split('\n');
    if (rows.last().isEmpty())
        rows.removeLast();
    QSet<QByteArray> existing;
    for (auto &row : rows) {
        if (row.isEmpty())
            continue;
        auto fields = row.split('\t');
        if ((fields.size() != 4 && fields.size() != 5) || fields.last().isEmpty() || existing.contains(fields.last()))
            return {};
        existing.insert(fields.last());
        if (positions.contains(fields.last())) {
            fields[1] = positions.take(fields.last());
            row = fields.join('\t');
        }
    }
    for (auto it = positions.begin(); it != positions.end(); ++it)
        rows.append("\t" + it.value() + "\t\t\t" + it.key());
    return rows.join('\n') + '\n';
}

QString autostartPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + "/autostart/alinear-layout.desktop";
}

// Keep the login command and positions in one atomic desktop entry. Only the
// fingerprint of the screen identities is stored, in connector order.
QByteArray fingerprint(const Layout &layout) {
    QMap<QString, QJsonArray> screens;
    for (const QScreen *screen : qGuiApp->screens()) {
        const QRect rect = layout.value(screen->name());
        screens.insert(screen->name(), {screen->name(), screen->manufacturer(), screen->model(),
                                       screen->serialNumber(), rect.width(), rect.height()});
    }
    QJsonArray identity{QGuiApplication::platformName()};
    for (const auto &screen : std::as_const(screens))
        identity.append(screen);
    return QCryptographicHash::hash(QJsonDocument(identity).toJson(QJsonDocument::Compact),
                                    QCryptographicHash::Sha256).toHex();
}

const QByteArray desktopHeader = "[Desktop Entry]\nType=Application\nName=Alinear\n"
                                 "Exec=alinear --restore\nTerminal=false\nX-Alinear-Layout=";

QByteArray desktopEntry(const QByteArray &previous, const Layout &layout) {
    if (!previous.isEmpty() && !previous.startsWith(desktopHeader))
        return {};
    QJsonArray data{QString::fromLatin1(fingerprint(layout))};
    for (const auto &rect : layout) {
        data.append(rect.x());
        data.append(rect.y());
    }
    return desktopHeader + QJsonDocument(data).toJson(QJsonDocument::Compact) + '\n';
}

std::optional<QByteArray> readSettings(const QString &path) {
    const QFileInfo info(path);
    if (info.isSymLink())
        return std::nullopt;
    if (!info.exists())
        return QByteArray();
    QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly))
        return std::nullopt;
    const QByteArray data = file.readAll();
    if (file.error() != QFileDevice::NoError)
        return std::nullopt;
    return data;
}

bool writeLayout(const QString &path, const Layout &layout, const std::optional<QByteArray> &reply = {}) {
    if (layout.size() < 2 || Outputs::current() != layout || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QLockFile lock(path + ".lock");
    if (!lock.tryLock())
        return false;
    const auto previous = readSettings(path);
    if (!previous)
        return false;
    const auto content = reply ? omarchySettings(*previous, layout, *reply) : desktopEntry(*previous, layout);
    if (content.isEmpty())
        return false;
    if (content == *previous)
        return true;
    QSaveFile output(path);
    output.setDirectWriteFallback(false);
    if (!output.open(QIODevice::WriteOnly) || output.write(content) != content.size())
        return false;
    // The desktop panel may replace its file without taking our lock.
    return readSettings(path) == previous && output.commit();
}

Layout restoredLayout(const QJsonArray &data, const Layout &current) {
    if (data.size() != 1 + 2 * current.size() || data.first().toString().toLatin1() != fingerprint(current))
        return {};
    Layout result;
    int index = 1;
    for (auto it = current.begin(); it != current.end(); ++it) {
        const int x = data.at(index++).toInt(INT_MAX);
        const int y = data.at(index++).toInt(INT_MAX);
        // Keep both edges and the span between any two edges in int range.
        if (x < INT_MIN / 2 || x > INT_MAX / 2 - it->width()
            || y < INT_MIN / 2 || y > INT_MAX / 2 - it->height())
            return {};
        const QRect rect(QPoint(x, y), it->size());
        for (const auto &other : std::as_const(result)) {
            if (rect.intersects(other))
                return {};
        }
        result.insert(it.key(), rect);
    }
    return result;
}

} // namespace

void LayoutStore::saveAutostart(const Layout &layout) {
    if (QStandardPaths::findExecutable("alinear").isEmpty()) {
        emit finished(Result::InstallRequired);
        return;
    }
    emit finished(writeLayout(autostartPath(), layout) ? Result::Saved : Result::Failed);
}

void LayoutStore::save(const Layout &layout) {
    if (qEnvironmentVariableIsEmpty("HYPRLAND_INSTANCE_SIGNATURE") || qEnvironmentVariableIsEmpty("OMARCHY_PATH")
        || !QGuiApplication::platformName().startsWith("wayland")) {
        saveAutostart(layout);
        return;
    }

    auto *query = new QProcess(this);
    connect(query, &QProcess::errorOccurred, this, [this, query](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            query->deleteLater();
            emit finished(Result::Failed);
        }
    });
    connect(query, &QProcess::finished, this, [this, query, layout](int code, QProcess::ExitStatus status) {
        query->deleteLater();
        const auto reply = query->readAllStandardOutput();
        if (code != 0 || status != QProcess::NormalExit || reply.isEmpty()) {
            emit finished(Result::Failed);
        } else if (reply.trimmed() == "unsupported") {
            saveAutostart(layout);
        } else {
            const QString path = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)
                + "/omarchy/monitors/settings";
            emit finished(writeLayout(path, layout, reply) ? Result::Saved : Result::Failed);
        }
    });
    QTimer::singleShot(3000, query, &QProcess::kill);
    query->start("hyprctl", {"repl", monitorQuery});
}

int LayoutStore::restoreAtLogin() {
    const auto entry = readSettings(autostartPath());
    if (!entry || !entry->startsWith(desktopHeader))
        return 1;
    const auto data = QJsonDocument::fromJson(entry->mid(desktopHeader.size())).array();
    if (data.isEmpty())
        return 1;

    Outputs outputs;
    std::unique_ptr<QQuickWindow> frame;
    // At login the compositor may still be publishing screens. Stop listening
    // as soon as the saved set is complete, or exit quietly after ten seconds.
    QTimer deadline;
    deadline.setSingleShot(true);
    QObject::connect(&deadline, &QTimer::timeout, &outputs, [] { QCoreApplication::quit(); });
    QObject::connect(&outputs, &Outputs::finished, &outputs, [](bool ok) { QCoreApplication::exit(ok ? 0 : 1); });
    const auto restore = [&] {
        if (!deadline.isActive() || !outputs.problem().isEmpty())
            return;
        const Layout current = Outputs::current();
        const Layout saved = restoredLayout(data, current);
        if (saved.isEmpty())
            return;
        deadline.stop();
        if (current == saved) {
            QCoreApplication::quit();
            return;
        }
        outputs.apply(current, saved);
        // Hyprland commits pending monitor rules at the start of a frame.
        // An idle desktop at login may otherwise wait for the first input.
        if (QGuiApplication::platformName().startsWith("wayland") && qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE")) {
            frame = std::make_unique<QQuickWindow>();
            frame->resize(1, 1);
            frame->setColor(Qt::transparent);
            frame->setFlags(Qt::FramelessWindowHint | Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
            auto *layer = LayerShellQt::Window::get(frame.get());
            layer->setScope("alinear-restore");
            layer->setActivateOnShow(false);
            layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
            frame->show();
        }
    };
    QObject::connect(&outputs, &Outputs::changed, &outputs, restore);
    deadline.start(10000);
    QTimer::singleShot(0, &outputs, restore);
    return QCoreApplication::exec();
}
