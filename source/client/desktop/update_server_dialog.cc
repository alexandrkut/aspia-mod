//
// Aspia Project
// Copyright (C) 2016-2026 Dmitry Chapyshev <dmitry@aspia.ru>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.
//

#include "client/desktop/update_server_dialog.h"

#include <QAbstractButton>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QUrl>

#include "base/build_config.h"
#include "base/logging.h"
#include "base/time_types.h"
#include "base/update/update_signatures.h"
#include "client/desktop/ui_update_server_dialog.h"
#include "client/storage/system_settings.h"
#include "common/desktop/msg_box.h"
#include "common/desktop/update_server_presets.h"

//--------------------------------------------------------------------------------------------------
UpdateServerDialog::UpdateServerDialog(QWidget* parent)
    : QDialog(parent),
      ui(std::make_unique<Ui::UpdateServerDialog>())
{
    LOG(INFO) << "Ctor";
    ui->setupUi(this);

    SystemSettings settings;

    ui->edit_server->setPlaceholderText(kUpdateServer);
    ui->edit_server->setText(settings.updateServer());
    ui->edit_public_key->setPlainText(QString::fromLatin1(settings.updatePublicKey().toHex()));

    fillUpdateServerPresetCombo(ui->combobox_update_server_preset);
    ui->combobox_update_server_preset->setCurrentIndex(
        presetIndexForServer(settings.updateServer()));

    connect(ui->combobox_update_server_preset, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int index)
    {
        if (index == kCustomUpdateServerPreset)
        {
            // A custom server is typed from scratch: drop the values of the previous preset.
            const QSignalBlocker server_blocker(ui->edit_server);
            const QSignalBlocker key_blocker(ui->edit_public_key);
            ui->edit_server->clear();
            ui->edit_public_key->clear();
            return;
        }

        // A preset fills both fields at once; the fields must not report that as a manual edit.
        const QSignalBlocker server_blocker(ui->edit_server);
        const QSignalBlocker key_blocker(ui->edit_public_key);
        applyUpdateServerPreset(index, ui->edit_server, ui->edit_public_key);
    });

    // A manually entered address or key is no preset anymore.
    connect(ui->edit_server, &QLineEdit::textEdited, this, [this]()
    {
        const QSignalBlocker blocker(ui->combobox_update_server_preset);
        ui->combobox_update_server_preset->setCurrentIndex(kCustomUpdateServerPreset);
    });
    connect(ui->edit_public_key, &QLineEdit::textEdited, this, [this]()
    {
        const QSignalBlocker blocker(ui->combobox_update_server_preset);
        ui->combobox_update_server_preset->setCurrentIndex(kCustomUpdateServerPreset);
    });

    connect(ui->button_original_update_server, &QPushButton::clicked, this, [this]()
    {
        MsgBox box(QMessageBox::Question,
                   tr("Switch to the original update server"),
                   tr("The client will check for updates at https://aspia.org/updates using the "
                      "public key of the original Aspia.\n\n"
                      "Updates from our server will no longer be offered.\n"
                      "When the original Aspia releases a version newer than the installed one, "
                      "the client will update to the original build; client settings are kept.\n"
                      "This is a one-way switch: to return to the mod, the server and key must be "
                      "entered again."),
                   QMessageBox::Yes | QMessageBox::No, this);
        box.setDefaultButton(QMessageBox::No);
        if (box.exec() != QMessageBox::Yes)
            return;

        // The original server is not a preset of the combo; the fields are saved by OK.
        const QSignalBlocker server_blocker(ui->edit_server);
        const QSignalBlocker key_blocker(ui->edit_public_key);
        applyUpdateServerPreset(kOriginalUpdateServerPreset, ui->edit_server, ui->edit_public_key);
        const QSignalBlocker combo_blocker(ui->combobox_update_server_preset);
        ui->combobox_update_server_preset->setCurrentIndex(kCustomUpdateServerPreset);
    });

    connect(ui->buttonbox, &QDialogButtonBox::clicked, this, &UpdateServerDialog::onButtonBoxClicked);

    QTimer::singleShot(MilliSeconds(0), this, [this]() { setFixedHeight(sizeHint().height()); });
}

//--------------------------------------------------------------------------------------------------
UpdateServerDialog::~UpdateServerDialog()
{
    LOG(INFO) << "Dtor";
}

//--------------------------------------------------------------------------------------------------
void UpdateServerDialog::onButtonBoxClicked(QAbstractButton* button)
{
    if (ui->buttonbox->standardButton(button) != QDialogButtonBox::Ok)
    {
        reject();
        return;
    }

    const QString server = ui->edit_server->text().trimmed();
    const QString public_key = ui->edit_public_key->toPlainText().simplified().remove(' ');

    if (!server.isEmpty())
    {
        QUrl url(server, QUrl::StrictMode);
        if (!url.isValid() || url.host().isEmpty() ||
            (url.scheme() != "https" && url.scheme() != "http"))
        {
            MsgBox::warning(this, tr("An invalid update server address was entered."));
            ui->edit_server->setFocus();
            ui->edit_server->selectAll();
            return;
        }
    }
    else if (!public_key.isEmpty())
    {
        MsgBox::warning(this, tr("Enter the update server address."));
        ui->edit_server->setFocus();
        return;
    }

    const QByteArray public_key_hex = public_key.toLower().toLatin1();
    const QByteArray public_key_bytes = QByteArray::fromHex(public_key_hex);
    if (!public_key.isEmpty() && (public_key_bytes.toHex() != public_key_hex ||
                                  !UpdateSignatures::isValidPublicKey(public_key_bytes)))
    {
        MsgBox::warning(this, tr("An invalid public key was entered."));
        ui->edit_public_key->setFocus();
        ui->edit_public_key->selectAll();
        return;
    }

    LOG(INFO) << "[ACTION] Update server changed";

    SystemSettings settings;
    settings.setUpdateServer(server);
    settings.setUpdatePublicKey(public_key_bytes);

    if (!settings.sync())
    {
        MsgBox::warning(this, tr("Failed to save the update server."));
        return;
    }

    accept();
}
