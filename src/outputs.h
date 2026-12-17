#pragma once

#include <QMap>
#include <QProcess>
#include <QRect>
#include <QTimer>

class QScreen;
class WaylandOutputs;
using Layout = QMap<QString, QRect>;

class Outputs : public QObject {
    Q_OBJECT
public:
    Outputs();
    static Layout current();
    static void normalize(Layout &layout);
    QString problem() const;
    void apply(const Layout &from, const Layout &to);

signals:
    void changed();
    void finished(bool success);

private:
    void watch(QScreen *screen);
    void check();
    void complete(bool success);
    bool hasOutputs(const Layout &layout) const;

    WaylandOutputs *m_wayland = nullptr;
    QProcess m_xrandr;
    QTimer m_timeout;
    Layout m_expected;
    bool m_accepted = false;
};
