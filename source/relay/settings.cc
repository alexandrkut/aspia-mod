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

#include "relay/settings.h"

#include <QFileInfo>

#include "base/build_config.h"
#include "base/logging.h"
#include "base/files/base_paths.h"
#include "base/files/file_util.h"

namespace {

using namespace Qt::StringLiterals;

// The literals hold their bytes statically, so naming a section costs no allocation.
const QByteArray kPeerSection = "peer"_ba;
const QByteArray kRouterSection = "router"_ba;

const char kRouterPublicKeyFile[] = "relay_mlkem.pub";
const qint64 kMaxRouterPublicKeyFileSize = 4096;

std::unique_ptr<const Settings> g_instance;

//--------------------------------------------------------------------------------------------------
QString configFilePath()
{
    // The override lets tests and unusual deployments point the relay at their own file.
    QString file_path = qEnvironmentVariable("ASPIA_RELAY_CONFIG_FILE");
    if (!file_path.isEmpty())
        return file_path;

    return BasePaths::appConfigDir() + "/relay.conf";
}

constexpr qint64 kDefaultPeerIdleTimeoutMinutes = 5;
constexpr quint32 kDefaultMaxPeerCount = 100;

// How a key of the table below is stored, which says both the accessor and the default it takes.
enum class ValueKind { UINT16, UINT32, INT64, TEXT };

struct KnownKey
{
    const QByteArray& section;
    const QByteArray& key;
    ValueKind kind;
    qlonglong number; // UINT16, UINT32 and INT64 keep their value here.
    const char* text; // TEXT keeps its value here.
};

// Every key the getters read, each with the value a file that does not mention it gets. load()
// writes these into a configuration that predates them, so an upgraded installation ends up with
// the whole key set. The relay keeps no secret in this file - its key to the router is a
// separate file - so nothing is left out of the table.
const KnownKey kKnownKeys[] =
{
    // [router]
    { kRouterSection, "address"_ba, ValueKind::TEXT, 0, "" },
    { kRouterSection, "port"_ba, ValueKind::UINT16, kDefaultRouterRelayTcpPort, "" },

    // [peer]
    { kPeerSection, "listen_interface"_ba, ValueKind::TEXT, 0, "" },
    { kPeerSection, "public_address"_ba, ValueKind::TEXT, 0, "" },
    { kPeerSection, "port"_ba, ValueKind::UINT16, kDefaultRelayPeerTcpPort, "" },
    { kPeerSection, "idle_timeout"_ba, ValueKind::INT64, kDefaultPeerIdleTimeoutMinutes, "" },
    { kPeerSection, "max_count"_ba, ValueKind::UINT32, kDefaultMaxPeerCount, "" }
};

} // namespace

//--------------------------------------------------------------------------------------------------
Settings::Settings()
    // Only the owner of the file may read and change it, as with the router configuration.
    : ini_(configFilePath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner)
{
    // Nothing
}

//--------------------------------------------------------------------------------------------------
Settings::~Settings() = default;

//--------------------------------------------------------------------------------------------------
// static
void Settings::load()
{
    std::unique_ptr<Settings> settings = std::make_unique<Settings>();
    settings->fillMissingKeys();
    g_instance = std::move(settings);
}

//--------------------------------------------------------------------------------------------------
// static
const Settings& Settings::instance()
{
    CHECK(g_instance) << "The configuration is not loaded";
    return *g_instance;
}

//--------------------------------------------------------------------------------------------------
QString Settings::filePath()
{
    return ini_.filePath();
}

//--------------------------------------------------------------------------------------------------
bool Settings::isEmpty() const
{
    return ini_.isEmpty();
}

//--------------------------------------------------------------------------------------------------
bool Settings::hasError() const
{
    return ini_.hasErrors();
}

//--------------------------------------------------------------------------------------------------
void Settings::reset()
{
    setRouterAddress("127.0.0.1");
    setRouterPort(kDefaultRouterRelayTcpPort);
    setListenInterface(QString());
    setPeerAddress(QString());
    setPeerPort(kDefaultRelayPeerTcpPort);
    setPeerIdleTimeout(Minutes(5));
    setMaxPeerCount(100);
}

//--------------------------------------------------------------------------------------------------
bool Settings::sync()
{
    return ini_.sync();
}

//--------------------------------------------------------------------------------------------------
void Settings::fillMissingKeys()
{
    // A file that was not read as a whole is never written: it stays for its owner to repair.
    if (ini_.hasErrors())
        return;

    // No file means no configuration at all - --create-config writes one, and a file of defaults
    // would only get in the way of that.
    if (!QFileInfo::exists(ini_.filePath()))
        return;

    bool added = false;

    for (const KnownKey& known : kKnownKeys)
    {
        if (ini_.contains(known.section, known.key))
            continue;

        switch (known.kind)
        {
            case ValueKind::UINT16:
                ini_.setUInt16Value(known.section, known.key,
                                    static_cast<quint16>(known.number));
                break;

            case ValueKind::UINT32:
                ini_.setUInt32Value(known.section, known.key,
                                    static_cast<quint32>(known.number));
                break;

            case ValueKind::INT64:
                ini_.setInt64Value(known.section, known.key, known.number);
                break;

            case ValueKind::TEXT:
                ini_.setStringValue(known.section, known.key, QString::fromUtf8(known.text));
                break;
        }

        added = true;
    }

    // A file that already has every key is not touched, so its mtime and its formatting survive.
    if (!added)
        return;

    if (sync())
        LOG(INFO) << "Added the keys missing from" << ini_.filePath();
    else
        LOG(ERROR) << "Unable to write the keys missing from" << ini_.filePath();
}

//--------------------------------------------------------------------------------------------------
void Settings::setRouterAddress(const QString& address)
{
    ini_.setStringValue(kRouterSection, "address", address);
}

//--------------------------------------------------------------------------------------------------
QString Settings::routerAddress() const
{
    return ini_.stringValue(kRouterSection, "address");
}

//--------------------------------------------------------------------------------------------------
void Settings::setRouterPort(quint16 port)
{
    ini_.setUInt16Value(kRouterSection, "port", port);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::routerPort() const
{
    return ini_.uint16Value(kRouterSection, "port", kDefaultRouterRelayTcpPort);
}

//--------------------------------------------------------------------------------------------------
QString Settings::routerPublicKeyFile() const
{
    return QFileInfo(ini_.filePath()).absolutePath() + "/" + kRouterPublicKeyFile;
}

//--------------------------------------------------------------------------------------------------
QByteArray Settings::routerPublicKey() const
{
    static const QByteArray public_key = [this]()
    {
        QByteArray buffer;
        if (!readFile(routerPublicKeyFile(), &buffer, kMaxRouterPublicKeyFileSize))
            return QByteArray();

        return QByteArray::fromHex(buffer);
    }();

    return public_key;
}

//--------------------------------------------------------------------------------------------------
void Settings::setListenInterface(const QString& iface)
{
    ini_.setStringValue(kPeerSection, "listen_interface", iface);
}

//--------------------------------------------------------------------------------------------------
QString Settings::listenInterface() const
{
    return ini_.stringValue(kPeerSection, "listen_interface");
}

//--------------------------------------------------------------------------------------------------
void Settings::setPeerAddress(const QString& address)
{
    ini_.setStringValue(kPeerSection, "public_address", address);
}

//--------------------------------------------------------------------------------------------------
QString Settings::peerAddress() const
{
    return ini_.stringValue(kPeerSection, "public_address");
}

//--------------------------------------------------------------------------------------------------
void Settings::setPeerPort(quint16 port)
{
    ini_.setUInt16Value(kPeerSection, "port", port);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::peerPort() const
{
    return ini_.uint16Value(kPeerSection, "port", kDefaultRelayPeerTcpPort);
}

//--------------------------------------------------------------------------------------------------
void Settings::setPeerIdleTimeout(Minutes timeout)
{
    ini_.setInt64Value(kPeerSection, "idle_timeout", timeout.count());
}

//--------------------------------------------------------------------------------------------------
Minutes Settings::peerIdleTimeout() const
{
    return Minutes(ini_.int64Value(kPeerSection, "idle_timeout", kDefaultPeerIdleTimeoutMinutes));
}

//--------------------------------------------------------------------------------------------------
void Settings::setMaxPeerCount(quint32 count)
{
    ini_.setUInt32Value(kPeerSection, "max_count", count);
}

//--------------------------------------------------------------------------------------------------
quint32 Settings::maxPeerCount() const
{
    static constexpr quint32 kMaxPeerCount = 1000;

    const quint32 count = ini_.uint32Value(kPeerSection, "max_count", kDefaultMaxPeerCount);
    if (count > kMaxPeerCount)
    {
        LOG(WARNING) << "Max peer count" << count << "exceeds limit" << kMaxPeerCount << ". Clamping";
        return kMaxPeerCount;
    }

    return count;
}
