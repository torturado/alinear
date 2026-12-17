#pragma once

#include "outputs.h"

// The compositor checks the configuration serial at apply time.
class WaylandOutputs final : public QObject {
    Q_OBJECT
public:
    explicit WaylandOutputs(QObject *parent);
    bool hasOutputs(const Layout &layout) const;
    void apply(const Layout &layout);
    bool supported() const;

signals:
    void changed();
    void finished(bool success);

private:
    class Manager;
    Manager *m_manager;
};
