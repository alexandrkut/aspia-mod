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

#include "common/desktop/update_server_presets.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QComboBox>
#include <QCoreApplication>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QUrl>

#include "base/build_config.h"

namespace {

// The comparable form of an update server address: the scheme and host in lower case, the port
// when it is not a default one, and the path without trailing slashes.
QString normalizeServer(const QString& server)
{
    const QUrl url(server.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty())
        return QString();

    QString path = url.path();
    while (path.endsWith(u'/'))
        path.chop(1);

    QString normalized = url.scheme().toLower() + u"://" + url.host().toLower();
    if (url.port() > 0)
        normalized += u":" + QString::number(url.port());
    return normalized + path;
}

QString toHex(QByteArrayView bytes)
{
    return QString::fromLatin1(QByteArray(bytes.data(), bytes.size()).toHex());
}

} // namespace

//--------------------------------------------------------------------------------------------------
int presetIndexForServer(const QString& server)
{
    const QString normalized = normalizeServer(server);
    if (normalized.isEmpty())
        return kCustomUpdateServerPreset;

    for (int preset : { kMainUpdateServerPreset, kMirrorUpdateServerPreset })
    {
        if (normalizeServer(presetServer(preset)) == normalized)
            return preset;
    }

    return kCustomUpdateServerPreset;
}

//--------------------------------------------------------------------------------------------------
QString presetName(int preset)
{
    switch (preset)
    {
        case kMainUpdateServerPreset:
            return QStringLiteral("main");
        case kMirrorUpdateServerPreset:
            return QStringLiteral("mirror");
        case kOriginalUpdateServerPreset:
            return QStringLiteral("original");
        default:
            return QString();
    }
}

//--------------------------------------------------------------------------------------------------
int presetIndexFromName(const QString& name)
{
    for (int preset : { kMainUpdateServerPreset, kMirrorUpdateServerPreset,
                        kOriginalUpdateServerPreset })
    {
        if (presetName(preset) == name)
            return preset;
    }

    return -1;
}

//--------------------------------------------------------------------------------------------------
QString presetServer(int preset)
{
    switch (preset)
    {
        case kMainUpdateServerPreset:
            return QString::fromLatin1(kUpdateServer);
        case kMirrorUpdateServerPreset:
            return QString::fromLatin1(kMirrorUpdateServer);
        case kOriginalUpdateServerPreset:
            return QString::fromLatin1(kOriginalUpdateServer);
        default:
            return QString();
    }
}

//--------------------------------------------------------------------------------------------------
QString presetPublicKey(int preset)
{
    switch (preset)
    {
        case kMainUpdateServerPreset:
        case kMirrorUpdateServerPreset:
            return modUpdatePublicKeyHex();
        case kOriginalUpdateServerPreset:
            return QString::fromLatin1(kOriginalUpdatePublicKey);
        default:
            return QString();
    }
}

//--------------------------------------------------------------------------------------------------
QString modUpdatePublicKeyHex()
{
    return toHex(kUpdatePublicKeys[0]);
}

//--------------------------------------------------------------------------------------------------
void fillUpdateServerPresetCombo(QComboBox* combo)
{
    if (!combo)
        return;

    combo->clear();
    combo->addItem(QCoreApplication::translate(
                       "UpdateServerPresets", "Main server (aspia.kn1ght.ru)"),
                   kMainUpdateServerPreset);
    combo->addItem(QCoreApplication::translate("UpdateServerPresets", "GitHub Pages mirror"),
                   kMirrorUpdateServerPreset);
    combo->addItem(QCoreApplication::translate("UpdateServerPresets", "Custom server..."),
                   kCustomUpdateServerPreset);
}

//--------------------------------------------------------------------------------------------------
void applyUpdateServerPreset(int preset, QLineEdit* server, QLineEdit* public_key)
{
    if (!server || !public_key || preset == kCustomUpdateServerPreset)
        return;

    const QString address = presetServer(preset);
    if (address.isEmpty())
        return;

    server->setText(address);
    public_key->setText(presetPublicKey(preset));
}

//--------------------------------------------------------------------------------------------------
void applyUpdateServerPreset(int preset, QLineEdit* server, QPlainTextEdit* public_key)
{
    if (!server || !public_key || preset == kCustomUpdateServerPreset)
        return;

    const QString address = presetServer(preset);
    if (address.isEmpty())
        return;

    server->setText(address);
    public_key->setPlainText(presetPublicKey(preset));
}
