#pragma once

#include <QMap>
#include <QObject>
#include <QPoint>

// The compositor checks the configuration serial at apply time.
class WaylandOutputs final : public QObject {
    Q_OBJECT
public:
    using Positions = QMap<QString, QPoint>;
    explicit WaylandOutputs(QObject *parent);
    bool matches(const Positions &expected) const;
    void apply(const Positions &positions);
    bool supported() const;

signals:
    void changed();
    void finished(bool success);

private:
    class Manager;
    Manager *m_manager;
};
