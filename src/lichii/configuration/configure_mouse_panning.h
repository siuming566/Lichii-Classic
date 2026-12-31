// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <memory>
#include <QDialog>

namespace Ui {
class ConfigureMousePanning;
}

class ConfigureMousePanning : public QDialog {
    Q_OBJECT

public:
    explicit ConfigureMousePanning(QWidget* parent, bool mouse_enabled_, float right_stick_deadzone,
                                   float right_stick_range);
    ~ConfigureMousePanning() override;

private:
    void ApplyConfiguration();
    void closeEvent(QCloseEvent* event) override;
    void SetConfiguration(float right_stick_deadzone, float right_stick_range);
    void SetDefaultConfiguration();
    void ConnectEvents();

    const bool mouse_enabled;
    std::unique_ptr<Ui::ConfigureMousePanning> ui;
};
