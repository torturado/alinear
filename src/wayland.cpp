#include "wayland.h"

#include <QPointer>
#include <QSet>
#include <QWaylandClientExtension>
#include <wayland-client.h>
#include "qwayland-wlr-output-management-unstable-v1.h"

namespace {

// Even unused modes need a listener for the server's finished event.
class Mode final : public QObject, public QtWayland::zwlr_output_mode_v1 {
public:
    Mode(::zwlr_output_mode_v1 *mode, QObject *parent) : QObject(parent), zwlr_output_mode_v1(mode) {}
    ~Mode() override { zwlr_output_mode_v1_destroy(object()); }
    void zwlr_output_mode_v1_finished() override { delete this; }
};

class Head final : public QObject, public QtWayland::zwlr_output_head_v1 {
public:
    Head(::zwlr_output_head_v1 *head, QObject *parent) : QObject(parent), zwlr_output_head_v1(head) {}
    ~Head() override { zwlr_output_head_v1_destroy(object()); }
    QString name;
    bool enabled = false;
    bool removed = false;

    void zwlr_output_head_v1_mode(::zwlr_output_mode_v1 *mode) override { new Mode(mode, parent()); }
    void zwlr_output_head_v1_name(const QString &value) override { name = value; }
    void zwlr_output_head_v1_enabled(int32_t value) override { enabled = value; }
    void zwlr_output_head_v1_finished() override { removed = true; }
};

class Configuration final : public QObject, public QtWayland::zwlr_output_configuration_v1 {
public:
    Configuration(::zwlr_output_configuration_v1 *config, WaylandOutputs *outputs)
        : QObject(outputs), zwlr_output_configuration_v1(config), owner(outputs) {}
    ~Configuration() override { destroy(); }

    void zwlr_output_configuration_v1_succeeded() override { finish(true); }
    void zwlr_output_configuration_v1_failed() override { finish(false); }
    void zwlr_output_configuration_v1_cancelled() override { finish(false); }

private:
    void finish(bool success) {
        auto *outputs = owner;
        delete this;
        emit outputs->finished(success);
    }
    WaylandOutputs *owner;
};

} // namespace

class WaylandOutputs::Manager final : public QWaylandClientExtensionTemplate<Manager>,
                                      public QtWayland::zwlr_output_manager_v1 {
public:
    explicit Manager(WaylandOutputs *outputs)
        : QWaylandClientExtensionTemplate(2), owner(outputs) {
        setParent(outputs);
        initialize();
    }

    void zwlr_output_manager_v1_head(::zwlr_output_head_v1 *head) override {
        heads.append(new Head(head, this));
    }

    void zwlr_output_manager_v1_done(uint32_t value) override {
        heads.removeIf([](Head *head) {
            if (!head->removed)
                return false;
            delete head;
            return true;
        });
        serial = value;
        ready = true;
        emit owner->changed();
    }

    void zwlr_output_manager_v1_finished() override {
        ready = false;
        stopped = true;
        zwlr_output_manager_v1_destroy(object());
        emit owner->changed();
    }

    ~Manager() override {
        if (isInitialized() && !stopped)
            zwlr_output_manager_v1_destroy(object());
    }

    WaylandOutputs *owner;
    QList<Head *> heads;
    QPointer<Configuration> pending;
    uint32_t serial = 0;
    bool ready = false;
    bool stopped = false;
};

WaylandOutputs::WaylandOutputs(QObject *parent) : QObject(parent), m_manager(new Manager(this)) {}

bool WaylandOutputs::supported() const {
    return m_manager->isActive() && m_manager->ready;
}

bool WaylandOutputs::hasOutputs(const Layout &layout) const {
    if (!supported())
        return false;
    QSet<QString> seen;
    qsizetype active = 0;
    for (const Head *head : m_manager->heads) {
        if (head->removed || head->name.isEmpty() || seen.contains(head->name))
            return false;
        seen.insert(head->name);
        if (head->enabled != layout.contains(head->name))
            return false;
        if (head->enabled)
            ++active;
    }
    return active == layout.size();
}

void WaylandOutputs::apply(const Layout &layout) {
    // Drop any late reply from a request that has already timed out.
    delete m_manager->pending.data();
    auto *config = new Configuration(m_manager->create_configuration(m_manager->serial), this);
    m_manager->pending = config;
    // All heads must be included. Leave mode, transform and scale unspecified
    // so the compositor keeps their exact values, including custom modes.
    for (Head *head : m_manager->heads) {
        if (!head->enabled) {
            config->disable_head(head->object());
            continue;
        }
        auto *target = config->enable_head(head->object());
        const QPoint point = layout.value(head->name).topLeft();
        zwlr_output_configuration_head_v1_set_position(target, point.x(), point.y());
        zwlr_output_configuration_head_v1_destroy(target);
    }
    config->apply();
}
