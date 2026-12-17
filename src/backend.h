#pragma once

#include "outputs.h"
#include "layoutstore.h"
#include <QVariantList>

class Backend final : public QObject {
    Q_OBJECT
    Q_PROPERTY(Phase phase READ phase NOTIFY changed)
    Q_PROPERTY(QVariantList monitors READ monitors NOTIFY changed)
    Q_PROPERTY(QRect bounds READ bounds NOTIFY changed)
    Q_PROPERTY(QString reference READ reference NOTIFY changed)
    Q_PROPERTY(QString target READ target NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool saving READ saving NOTIFY changed)
    Q_PROPERTY(int remaining READ remaining NOTIFY changed)
    Q_PROPERTY(int edge READ edge NOTIFY guideChanged)
    Q_PROPERTY(int guide READ guide NOTIFY guideChanged)
    Q_PROPERTY(QSize referenceSize READ referenceSize NOTIFY changed)

public:
    enum Phase { Idle, Guiding, Preview, Applying, Confirming, Reverting };
    Q_ENUM(Phase)
    enum Edge { Left, Right, Top, Bottom };
    Q_ENUM(Edge)

    Backend();
    Phase phase() const { return m_phase; }
    QString reference() const { return m_reference; }
    QString target() const { return m_target; }
    QString message() const;
    bool ready() const;
    bool saving() const { return m_saving; }
    QVariantList monitors() const;
    QRect bounds() const;
    int remaining() const { return m_remaining; }
    int edge() const { return m_edge; }
    int guide() const { return m_guide; }
    QSize referenceSize() const { return m_original.value(m_reference).size(); }

    Q_INVOKABLE void select(const QString &name);
    Q_INVOKABLE void start();
    Q_INVOKABLE void point(int edge, int position);
    Q_INVOKABLE void preview();
    Q_INVOKABLE void apply();
    Q_INVOKABLE void keep();
    Q_INVOKABLE void save();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE bool requestClose();
    void guideFailed();

signals:
    void changed();
    void guideChanged();
    void showGuides();
    void hideGuides();

private:
    void refresh();
    void reset(const QString &notice = {});
    void completed(bool success);
    const Layout &displayed() const;
    Outputs m_outputs;
    LayoutStore m_store;
    bool m_saving = false;
    Phase m_phase = Idle;
    Layout m_original;
    Layout m_preview;
    QString m_reference;
    QString m_target;
    QString m_notice;
    int m_edge = Right;
    int m_guide = 0;
    int m_remaining = 0;
    QTimer m_countdown;
    bool m_closing = false;
};
