#pragma once

#include "outputs.h"

class LayoutStore final : public QObject {
    Q_OBJECT
public:
    enum class Result { Saved, InstallRequired, Failed };
    void save(const Layout &layout);
    static int restoreAtLogin();

signals:
    void finished(Result result);

private:
    void saveAutostart(const Layout &layout);
};
