#include "backend.h"

#include <QGuiApplication>
#include <QScreen>
#include <QSet>

// A pointer can cross an edge, but not a gap or a single shared corner.
static QSet<QString> reachable(const Layout &layout, const QString &start) {
    QSet<QString> reached{start};
    QStringList queue{start};
    while (!queue.isEmpty()) {
        const QRect rect = layout.value(queue.takeFirst());
        for (auto it = layout.begin(); it != layout.end(); ++it) {
            if (reached.contains(it.key()))
                continue;
            if (rect.adjusted(-1, 0, 1, 0).intersects(*it) || rect.adjusted(0, -1, 0, 1).intersects(*it)) {
                queue.append(it.key());
                reached.insert(it.key());
            }
        }
    }
    return reached;
}

Backend::Backend() {
    connect(&m_outputs, &Outputs::changed, this, &Backend::refresh);
    connect(&m_outputs, &Outputs::finished, this, &Backend::completed);
    connect(&m_store, &LayoutStore::finished, this, [this](LayoutStore::Result result) {
        m_saving = false;
        if (result == LayoutStore::Result::Saved) {
            reset(tr("Layout saved for future logins."));
        } else if (Outputs::current() != displayed() || !m_outputs.problem().isEmpty()) {
            reset(tr("Displays changed. Check the current layout."));
        } else {
            m_notice = result == LayoutStore::Result::InstallRequired
                ? tr("Add alinear to your PATH to restore the layout at login.")
                : tr("Could not save the layout. Check permissions and try again.");
            if (m_phase == Confirming)
                m_countdown.start(1000);
            emit changed();
        }
    });
    connect(&m_countdown, &QTimer::timeout, this, [this] {
        if (--m_remaining <= 0)
            cancel();
        else
            emit changed();
    });
    reset();
}

void Backend::refresh() {
    if (m_saving)
        return;
    if (m_phase == Idle) {
        reset(m_original == Outputs::current() ? m_notice : QString());
    } else if (Outputs::current() != displayed() || !m_outputs.problem().isEmpty()) {
        reset(tr("Displays changed. Check the current layout."));
    }
}

void Backend::reset(const QString &notice) {
    m_countdown.stop();
    if (m_phase == Guiding)
        emit hideGuides();
    m_phase = Idle;
    m_original = Outputs::current();
    m_preview.clear();
    m_notice = notice;
    if (!m_original.contains(m_reference))
        m_reference = qGuiApp->primaryScreen() ? qGuiApp->primaryScreen()->name() : QString();
    if (!m_original.contains(m_target) || m_target == m_reference) {
        QStringList others = m_original.keys();
        others.removeAll(m_reference);
        m_target = others.value(0);
    }
    emit changed();
    if (m_closing) {
        m_closing = false;
        if (notice.isEmpty())
            QCoreApplication::quit();
    }
}

const Layout &Backend::displayed() const {
    return m_phase == Idle || m_phase == Guiding ? m_original : m_preview;
}

QVariantList Backend::monitors() const {
    QVariantList result;
    const auto &layout = displayed();
    for (auto it = layout.begin(); it != layout.end(); ++it)
        result.append(QVariantMap{{"name", it.key()}, {"rect", *it}});
    return result;
}

QRect Backend::bounds() const {
    QRect result;
    for (const QRect &rect : displayed())
        result |= rect;
    return result;
}

QString Backend::message() const {
    const QString problem = m_phase == Idle ? m_outputs.problem() : QString();
    return problem.isEmpty() ? m_notice : problem;
}

bool Backend::ready() const {
    return !m_saving && m_phase == Idle && m_outputs.problem().isEmpty();
}

void Backend::select(const QString &name) {
    if (!ready() || !m_original.contains(name))
        return;
    if (name == m_reference)
        m_reference = m_target;
    m_target = name;
    m_notice.clear();
    emit changed();
}

void Backend::start() {
    if (!ready() || m_original != Outputs::current())
        return;
    const QRect ref = m_original.value(m_reference);
    const QRect target = m_original.value(m_target);
    // Start on the side currently facing the second screen.
    if (target.right() < ref.left())
        m_edge = Left;
    else if (target.left() > ref.right())
        m_edge = Right;
    else
        m_edge = target.top() > ref.bottom() ? Bottom : Top;
    m_guide = (m_edge <= Right ? ref.height() : ref.width()) / 2;
    m_phase = Guiding;
    m_notice.clear();
    emit changed();
    emit showGuides();
}

void Backend::guideFailed() {
    if (m_phase == Guiding)
        reset(tr("Could not open the guides on both monitors."));
}

void Backend::point(int edge, int position) {
    if (m_phase != Guiding || edge < Left || edge > Bottom)
        return;
    const auto size = referenceSize();
    m_edge = edge;
    m_guide = qBound(0, position, (edge <= Right ? size.height() : size.width()) - 1);
    emit guideChanged();
}

void Backend::preview() {
    if (m_phase != Guiding)
        return;
    const QRect ref = m_original.value(m_reference);
    QRect target = m_original.value(m_target);
    // Match the fixed crosshair's centre pixel to the chosen guide.
    if (m_edge <= Right) {
        target.moveTo(m_edge == Left ? ref.x() - target.width() : ref.x() + ref.width(),
                      ref.y() + m_guide - target.height() / 2);
    } else {
        target.moveTo(ref.x() + m_guide - target.width() / 2,
                      m_edge == Top ? ref.y() - target.height() : ref.y() + ref.height());
    }
    m_preview = m_original;
    m_preview[m_target] = target;
    Outputs::normalize(m_preview);
    if (m_preview == m_original) {
        reset(tr("The monitors already line up at this point."));
        return;
    }
    for (auto it = m_original.begin(); it != m_original.end(); ++it) {
        if (it.key() != m_target && it->intersects(target)) {
            reset(tr("The new position overlaps %1. Choose another point.").arg(it.key()));
            return;
        }
    }
    if (m_original.size() > 2 && !reachable(m_preview, m_target).contains(reachable(m_original, m_target))) {
        reset(tr("This would isolate a monitor. Move an outer monitor first."));
        return;
    }
    emit hideGuides();
    m_phase = Preview;
    emit changed();
}

void Backend::apply() {
    if (m_phase != Preview)
        return;
    m_phase = Applying;
    emit changed();
    m_outputs.apply(m_original, m_preview);
}

void Backend::completed(bool success) {
    if (m_phase == Reverting) {
        reset(success ? QString() : tr("Could not restore the layout. Check display settings."));
    } else if (!success) {
        if (Outputs::current() == m_preview) {
            m_phase = Confirming;
            cancel();
        } else {
            reset(tr("Could not apply the layout. Check display settings."));
        }
    } else {
        m_phase = Confirming;
        m_remaining = 15;
        if (m_closing)
            cancel();
        else {
            m_countdown.start(1000);
            emit changed();
        }
    }
}

void Backend::keep() {
    if (!m_saving && m_phase == Confirming)
        reset(tr("Layout applied for this session."));
}

void Backend::save() {
    if (m_saving || (m_phase != Idle && m_phase != Confirming))
        return;
    if (Outputs::current() != displayed() || !m_outputs.problem().isEmpty()) {
        reset(tr("Displays changed. Check the current layout."));
        return;
    }
    m_countdown.stop();
    m_saving = true;
    m_notice.clear();
    emit changed();
    m_store.save(displayed());
}

void Backend::cancel() {
    if (m_saving)
        return;
    if (m_phase == Confirming) {
        m_countdown.stop();
        m_phase = Reverting;
        emit changed();
        m_outputs.apply(m_preview, m_original);
    } else if (m_phase == Guiding || m_phase == Preview) {
        reset();
    }
}

bool Backend::requestClose() {
    if (m_saving)
        return false;
    if (m_phase == Idle || m_phase == Preview)
        return true;
    if (m_phase != Guiding)
        m_closing = true;
    cancel();
    return false;
}
