//
// Aspia Project
// Copyright (C) 2016-2026 Dmitry Chapyshev <dmitry@aspia.ru>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.
//

#ifndef CLIENT_DESKTOP_MANAGEMENT_ROUTER_HOST_CONFIG_DIALOG_H
#define CLIENT_DESKTOP_MANAGEMENT_ROUTER_HOST_CONFIG_DIALOG_H

#include <QDialog>

#include <memory>

#include "client/router/router_controller.h"
#include "client/router/router_session.h"

namespace proto::router {
class HostTelemetryResult;
} // namespace proto::router

class QComboBox;
class QLineEdit;
class QCheckBox;
class QLabel;

class ComboBoxShadow;

class RouterHostConfigDialog final : public QDialog
{
    Q_OBJECT

public:
    RouterHostConfigDialog(qint64 host_id, QWidget* parent);
    ~RouterHostConfigDialog() final;

private slots:
    void onApply();
    void onTelemetryReceived(const proto::router::HostTelemetryResult& result);

private:
    void requestTelemetry();
    void applyResult(const proto::router::HostResult& result);
    bool validate() const;
    void applyOriginalServerPreset();
    void clearServerAndKey();
    void selectPresetForServer(const QString& server);
    void selectCustomPreset();

    qint64 host_id_ = 0;

    ComboBoxShadow* combo_preset_ = nullptr;
    QLineEdit* edit_server_ = nullptr;
    QLineEdit* edit_public_key_ = nullptr;
    QComboBox* combo_channel_ = nullptr;
    QCheckBox* check_auto_update_ = nullptr;
    QComboBox* combo_frequency_ = nullptr;
    QLabel* label_status_ = nullptr;
};

#endif // CLIENT_DESKTOP_MANAGEMENT_ROUTER_HOST_CONFIG_DIALOG_H
