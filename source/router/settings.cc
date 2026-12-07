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

#include "router/settings.h"

#include <QFileInfo>

#include "base/build_config.h"
#include "base/logging.h"
#include "base/crypto/secure_byte_array.h"
#include "base/crypto/secure_string.h"
#include "base/files/base_paths.h"
#include "base/net/net_utils.h"
#include "proto/router.h"
#include "proto/router_constants.h"

namespace {

using namespace Qt::StringLiterals;

// The literals hold their bytes statically, so naming a section costs no allocation.
const QByteArray kClientSection = "client"_ba;
const QByteArray kHostSection = "host"_ba;
const QByteArray kRelaySection = "relay"_ba;
const QByteArray kRouterSection = "router"_ba;
const QByteArray kSmtpSection = "smtp"_ba;
const QByteArray kStunSection = "stun"_ba;

const QByteArray kListenInterfaceKey = "listen_interface"_ba;
const QByteArray kMlkemSeedKey = "mlkem_seed"_ba;
const QByteArray kWhiteListKey = "white_list"_ba;

// A semicolon starts a comment in an ini file.
constexpr auto kWhiteListSeparator = ',';

constexpr quint16 kDefaultAccessLogDays = 45;
constexpr quint16 kDefaultDeviceTokenDays = 14;

constexpr quint16 kDefaultSmtpPort = 587;
constexpr Settings::SmtpSecurity kDefaultSmtpSecurity = Settings::SmtpSecurity::STARTTLS;

std::unique_ptr<const Settings> g_instance;

//--------------------------------------------------------------------------------------------------
const char* smtpSecurityName(Settings::SmtpSecurity security)
{
    switch (security)
    {
        case Settings::SmtpSecurity::NONE: return "none";
        case Settings::SmtpSecurity::STARTTLS: return "starttls";
        case Settings::SmtpSecurity::TLS: return "tls";
    }

    return "starttls";
}

//--------------------------------------------------------------------------------------------------
bool isValidWhiteListEntry(const QString& entry)
{
    if (NetUtils::isValidIpAddress(entry))
        return true;
    return NetUtils::isValidSubnet(entry);
}

//--------------------------------------------------------------------------------------------------
QString configFilePath()
{
    // The override lets tests and unusual deployments point the router at their own file.
    QString file_path = qEnvironmentVariable("ASPIA_ROUTER_CONFIG_FILE");
    if (!file_path.isEmpty())
        return file_path;

    return BasePaths::appConfigDir() + "/router.conf";
}

// How a key of the table below is stored, which says both the accessor and the default it takes.
enum class ValueKind { UINT16, INT64, BOOLEAN, TEXT };

struct KnownKey
{
    const QByteArray& section;
    const QByteArray& key;
    ValueKind kind;
    qlonglong number; // UINT16, INT64 and BOOLEAN keep their value here.
    const char* text; // TEXT keeps its value here.
};

// Every key the getters read, each with the value a file that does not mention it gets. load()
// writes these into a configuration that predates them, so an upgraded installation ends up with
// the whole key set and the file says what the router actually uses.
//
// The values are the ones the getters fall back to, taken from the same constants, so the table
// and the getters cannot drift apart. Secrets are deliberately absent: a private key, a seed and
// a password have no default to write - --create-config creates them.
const KnownKey kKnownKeys[] =
{
    // [host]
    { kHostSection, "port"_ba, ValueKind::UINT16, kDefaultRouterHostTcpPort, "" },
    { kHostSection, kListenInterfaceKey, ValueKind::TEXT, 0, "" },
    { kHostSection, kWhiteListKey, ValueKind::TEXT, 0, "" },

    // [client]
    { kClientSection, "port"_ba, ValueKind::UINT16, kDefaultRouterClientTcpPort, "" },
    { kClientSection, kListenInterfaceKey, ValueKind::TEXT, 0, "" },
    { kClientSection, kWhiteListKey, ValueKind::TEXT, 0, "" },

    // [relay]
    { kRelaySection, "port"_ba, ValueKind::UINT16, kDefaultRouterRelayTcpPort, "" },
    { kRelaySection, kListenInterfaceKey, ValueKind::TEXT, 0, "" },
    { kRelaySection, kWhiteListKey, ValueKind::TEXT, 0, "" },

    // [router]
    { kRouterSection, "access_log_days"_ba, ValueKind::INT64, kDefaultAccessLogDays, "" },
    { kRouterSection, "device_token_days"_ba, ValueKind::INT64, kDefaultDeviceTokenDays, "" },
    { kRouterSection, "two_factor_admin"_ba, ValueKind::BOOLEAN, 1, "" },
    { kRouterSection, "two_factor_manager"_ba, ValueKind::BOOLEAN, 1, "" },
    { kRouterSection, "two_factor_operator"_ba, ValueKind::BOOLEAN, 1, "" },
    { kRouterSection, "allow_legacy_handshake"_ba, ValueKind::BOOLEAN, 0, "" },

    // [stun]
    { kStunSection, "enabled"_ba, ValueKind::BOOLEAN, 1, "" },
    { kStunSection, "port"_ba, ValueKind::UINT16, kDefaultStunPort, "" },
    { kStunSection, kListenInterfaceKey, ValueKind::TEXT, 0, "" },

    // [smtp]
    { kSmtpSection, "server"_ba, ValueKind::TEXT, 0, "" },
    { kSmtpSection, "port"_ba, ValueKind::UINT16, kDefaultSmtpPort, "" },
    { kSmtpSection, "security"_ba, ValueKind::TEXT, 0, smtpSecurityName(kDefaultSmtpSecurity) },
    { kSmtpSection, "user"_ba, ValueKind::TEXT, 0, "" },
    { kSmtpSection, "from"_ba, ValueKind::TEXT, 0, "" }
};

} // namespace
//--------------------------------------------------------------------------------------------------
Settings::Settings()
    // The file carries private keys, so no one but its owner may read it. Qt maps the permissions
    // to file modes only on posix; on windows the file is guarded by the ACL of its directory.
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
    setHostPort(kDefaultRouterHostTcpPort);
    setClientPort(kDefaultRouterClientTcpPort);
    setRelayPort(kDefaultRouterRelayTcpPort);
    setClientListenInterface(QString());
    setHostListenInterface(QString());
    setRelayListenInterface(QString());
    setStunListenInterface(QString());
    setHostPrivateKey(SecureByteArray());
    setClientMlkemSeed(SecureByteArray());
    setHostMlkemSeed(SecureByteArray());
    setRelayMlkemSeed(SecureByteArray());
    setClientWhiteList(WhiteList());
    setHostWhiteList(WhiteList());
    setRelayWhiteList(WhiteList());
    setEnableStun(true);
    setStunPort(kDefaultStunPort);

    setTwoFactorForAdmin(true);
    setTwoFactorForManager(true);
    setTwoFactorForOperator(true);
    setAllowLegacyHandshake(false);
    setAccessLogDays(kDefaultAccessLogDays);
    setDeviceTokenDays(kDefaultDeviceTokenDays);
    setSmtpServer(QString());
    setSmtpPort(kDefaultSmtpPort);
    setSmtpSecurity(kDefaultSmtpSecurity);
    setSmtpUser(QString());
    setSmtpPassword(SecureString());
    setSmtpFrom(QString());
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

    // No file means no configuration at all - --create-config writes one, secrets included, and a
    // file of defaults without them would only get in the way of that.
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

            case ValueKind::INT64:
                ini_.setInt64Value(known.section, known.key, known.number);
                break;

            case ValueKind::BOOLEAN:
                ini_.setBooleanValue(known.section, known.key, known.number != 0);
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
void Settings::setHostPort(quint16 port)
{
    ini_.setUInt16Value(kHostSection, "port", port);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::hostPort() const
{
    return ini_.uint16Value(kHostSection, "port", kDefaultRouterHostTcpPort);
}

//--------------------------------------------------------------------------------------------------
void Settings::setClientPort(quint16 port)
{
    ini_.setUInt16Value(kClientSection, "port", port);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::clientPort() const
{
    return ini_.uint16Value(kClientSection, "port", kDefaultRouterClientTcpPort);
}

//--------------------------------------------------------------------------------------------------
void Settings::setRelayPort(quint16 port)
{
    ini_.setUInt16Value(kRelaySection, "port", port);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::relayPort() const
{
    return ini_.uint16Value(kRelaySection, "port", kDefaultRouterRelayTcpPort);
}

//--------------------------------------------------------------------------------------------------
void Settings::setClientListenInterface(const QString& iface)
{
    setListenInterface(kClientSection, iface);
}

//--------------------------------------------------------------------------------------------------
QString Settings::clientListenInterface() const
{
    return listenInterface(kClientSection);
}

//--------------------------------------------------------------------------------------------------
void Settings::setHostListenInterface(const QString& iface)
{
    setListenInterface(kHostSection, iface);
}

//--------------------------------------------------------------------------------------------------
QString Settings::hostListenInterface() const
{
    return listenInterface(kHostSection);
}

//--------------------------------------------------------------------------------------------------
void Settings::setRelayListenInterface(const QString& iface)
{
    setListenInterface(kRelaySection, iface);
}

//--------------------------------------------------------------------------------------------------
QString Settings::relayListenInterface() const
{
    return listenInterface(kRelaySection);
}

//--------------------------------------------------------------------------------------------------
void Settings::setStunListenInterface(const QString& iface)
{
    setListenInterface(kStunSection, iface);
}

//--------------------------------------------------------------------------------------------------
QString Settings::stunListenInterface() const
{
    return listenInterface(kStunSection);
}

//--------------------------------------------------------------------------------------------------
void Settings::setHostPrivateKey(const SecureByteArray& private_key)
{
    ini_.setBinaryValue(kHostSection, "private_key", private_key.toByteArray());
}

//--------------------------------------------------------------------------------------------------
std::optional<SecureByteArray> Settings::hostPrivateKey() const
{
    if (ini_.stringValue(kHostSection, "private_key").isEmpty())
        return std::nullopt;

    return SecureByteArray(ini_.binaryValue(kHostSection, "private_key"));
}

//--------------------------------------------------------------------------------------------------
void Settings::setClientMlkemSeed(const SecureByteArray& seed)
{
    ini_.setBinaryValue(kClientSection, kMlkemSeedKey, seed.toByteArray());
}

//--------------------------------------------------------------------------------------------------
std::optional<SecureByteArray> Settings::clientMlkemSeed() const
{
    if (ini_.stringValue(kClientSection, kMlkemSeedKey).isEmpty())
        return std::nullopt;

    return SecureByteArray(ini_.binaryValue(kClientSection, kMlkemSeedKey));
}

//--------------------------------------------------------------------------------------------------
void Settings::setHostMlkemSeed(const SecureByteArray& seed)
{
    ini_.setBinaryValue(kHostSection, kMlkemSeedKey, seed.toByteArray());
}

//--------------------------------------------------------------------------------------------------
std::optional<SecureByteArray> Settings::hostMlkemSeed() const
{
    if (ini_.stringValue(kHostSection, kMlkemSeedKey).isEmpty())
        return std::nullopt;

    return SecureByteArray(ini_.binaryValue(kHostSection, kMlkemSeedKey));
}

//--------------------------------------------------------------------------------------------------
void Settings::setRelayMlkemSeed(const SecureByteArray& seed)
{
    ini_.setBinaryValue(kRelaySection, kMlkemSeedKey, seed.toByteArray());
}

//--------------------------------------------------------------------------------------------------
std::optional<SecureByteArray> Settings::relayMlkemSeed() const
{
    if (ini_.stringValue(kRelaySection, kMlkemSeedKey).isEmpty())
        return std::nullopt;

    return SecureByteArray(ini_.binaryValue(kRelaySection, kMlkemSeedKey));
}

//--------------------------------------------------------------------------------------------------
void Settings::setClientWhiteList(const WhiteList& list)
{
    setWhiteList(kClientSection, list);
}

//--------------------------------------------------------------------------------------------------
Settings::WhiteList Settings::clientWhiteList() const
{
    return whiteList(kClientSection);
}

//--------------------------------------------------------------------------------------------------
void Settings::setHostWhiteList(const WhiteList& list)
{
    setWhiteList(kHostSection, list);
}

//--------------------------------------------------------------------------------------------------
Settings::WhiteList Settings::hostWhiteList() const
{
    return whiteList(kHostSection);
}

//--------------------------------------------------------------------------------------------------
void Settings::setRelayWhiteList(const WhiteList& list)
{
    setWhiteList(kRelaySection, list);
}

//--------------------------------------------------------------------------------------------------
Settings::WhiteList Settings::relayWhiteList() const
{
    return whiteList(kRelaySection);
}

//--------------------------------------------------------------------------------------------------
void Settings::setSeedKey(const QByteArray &seed_key)
{
    ini_.setBinaryValue(kRouterSection, "seed_key", seed_key);
}

//--------------------------------------------------------------------------------------------------
QByteArray Settings::seedKey() const
{
    return ini_.binaryValue(kRouterSection, "seed_key");
}

//--------------------------------------------------------------------------------------------------
void Settings::setEnableStun(bool enable)
{
    ini_.setBooleanValue(kStunSection, "enabled", enable);
}

//--------------------------------------------------------------------------------------------------
bool Settings::isStunEnabled() const
{
    return ini_.booleanValue(kStunSection, "enabled", true);
}

//--------------------------------------------------------------------------------------------------
void Settings::setStunPort(quint16 port)
{
    ini_.setUInt16Value(kStunSection, "port", port);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::stunPort() const
{
    return ini_.uint16Value(kStunSection, "port", kDefaultStunPort);
}

//--------------------------------------------------------------------------------------------------
void Settings::setAccessLogDays(quint16 days)
{
    ini_.setUInt16Value(kRouterSection, "access_log_days", days);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::accessLogDays() const
{
    static constexpr qint64 kMinAccessLogDays = 1;
    static constexpr qint64 kMaxAccessLogDays = 365;

    const qint64 days = ini_.int64Value(kRouterSection, "access_log_days", kDefaultAccessLogDays);
    const qint64 clamped = std::clamp(days, kMinAccessLogDays, kMaxAccessLogDays);
    if (clamped != days)
        LOG(WARNING) << "Access log days" << days << "out of range, using" << clamped;

    return static_cast<quint16>(clamped);
}

//--------------------------------------------------------------------------------------------------
void Settings::setTwoFactorForAdmin(bool enabled)
{
    ini_.setBooleanValue(kRouterSection, "two_factor_admin", enabled);
}

//--------------------------------------------------------------------------------------------------
bool Settings::isTwoFactorForAdminEnabled() const
{
    return ini_.booleanValue(kRouterSection, "two_factor_admin", true);
}

//--------------------------------------------------------------------------------------------------
void Settings::setTwoFactorForManager(bool enabled)
{
    ini_.setBooleanValue(kRouterSection, "two_factor_manager", enabled);
}

//--------------------------------------------------------------------------------------------------
bool Settings::isTwoFactorForManagerEnabled() const
{
    return ini_.booleanValue(kRouterSection, "two_factor_manager", true);
}

//--------------------------------------------------------------------------------------------------
void Settings::setTwoFactorForOperator(bool enabled)
{
    ini_.setBooleanValue(kRouterSection, "two_factor_operator", enabled);
}

//--------------------------------------------------------------------------------------------------
bool Settings::isTwoFactorForOperatorEnabled() const
{
    return ini_.booleanValue(kRouterSection, "two_factor_operator", true);
}

//--------------------------------------------------------------------------------------------------
bool Settings::isTwoFactorEnabledFor(quint32 session_type) const
{
    switch (session_type)
    {
        case proto::router::SESSION_TYPE_ADMIN:
            return isTwoFactorForAdminEnabled();

        case proto::router::SESSION_TYPE_MANAGER:
            return isTwoFactorForManagerEnabled();

        case proto::router::SESSION_TYPE_OPERATOR:
            return isTwoFactorForOperatorEnabled();

        default:
            // A role this build does not name keeps its second factor. The settings exist to let
            // one role through without a code, and an unknown role is not one somebody meant to
            // let through - it is a role that was added after these switches were written.
            LOG(WARNING) << "Unknown role " << session_type << ". The second factor stays required";
            return true;
    }
}

//--------------------------------------------------------------------------------------------------
void Settings::setAllowLegacyHandshake(bool enable)
{
    ini_.setBooleanValue(kRouterSection, "allow_legacy_handshake", enable);
}

//--------------------------------------------------------------------------------------------------
bool Settings::allowLegacyHandshake() const
{
    return ini_.booleanValue(kRouterSection, "allow_legacy_handshake", false);
}

//--------------------------------------------------------------------------------------------------
void Settings::setDeviceTokenDays(quint16 days)
{
    ini_.setUInt16Value(kRouterSection, "device_token_days", days);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::deviceTokenDays() const
{
    static constexpr qint64 kMinDeviceTokenDays = 1;
    static constexpr qint64 kMaxDeviceTokenDays = 365;

    const qint64 days = ini_.int64Value(kRouterSection, "device_token_days", kDefaultDeviceTokenDays);
    const qint64 clamped = std::clamp<qint64>(
        days, proto::router::kMinDeviceTokenDays, proto::router::kMaxDeviceTokenDays);
    if (clamped != days)
        LOG(WARNING) << "Device token days" << days << "out of range, using" << clamped;

    return static_cast<quint16>(clamped);
}

//--------------------------------------------------------------------------------------------------
void Settings::setSmtpServer(const QString& server)
{
    ini_.setStringValue(kSmtpSection, "server", server);
}

//--------------------------------------------------------------------------------------------------
QString Settings::smtpServer() const
{
    return ini_.stringValue(kSmtpSection, "server");
}

//--------------------------------------------------------------------------------------------------
void Settings::setSmtpPort(quint16 port)
{
    ini_.setUInt16Value(kSmtpSection, "port", port);
}

//--------------------------------------------------------------------------------------------------
quint16 Settings::smtpPort() const
{
    return ini_.uint16Value(kSmtpSection, "port", kDefaultSmtpPort);
}

//--------------------------------------------------------------------------------------------------
void Settings::setSmtpSecurity(SmtpSecurity security)
{
    ini_.setStringValue(kSmtpSection, "security", smtpSecurityName(security));
}

//--------------------------------------------------------------------------------------------------
Settings::SmtpSecurity Settings::smtpSecurity() const
{
    const QString value = ini_.stringValue(kSmtpSection, "security", smtpSecurityName(kDefaultSmtpSecurity));

    for (SmtpSecurity security : { SmtpSecurity::NONE, SmtpSecurity::STARTTLS, SmtpSecurity::TLS })
    {
        if (value == smtpSecurityName(security))
            return security;
    }

    LOG(WARNING) << "Unknown SMTP security" << value << "is replaced by" << smtpSecurityName(kDefaultSmtpSecurity);
    return kDefaultSmtpSecurity;
}

//--------------------------------------------------------------------------------------------------
void Settings::setSmtpUser(const QString& user)
{
    ini_.setStringValue(kSmtpSection, "user", user);
}

//--------------------------------------------------------------------------------------------------
QString Settings::smtpUser() const
{
    return ini_.stringValue(kSmtpSection, "user");
}

//--------------------------------------------------------------------------------------------------
void Settings::setSmtpPassword(const SecureString& password)
{
    ini_.setStringValue(kSmtpSection, "password", password.toString());
}

//--------------------------------------------------------------------------------------------------
SecureString Settings::smtpPassword() const
{
    return SecureString(ini_.stringValue(kSmtpSection, "password"));
}

//--------------------------------------------------------------------------------------------------
void Settings::setSmtpFrom(const QString& address)
{
    ini_.setStringValue(kSmtpSection, "from", address);
}

//--------------------------------------------------------------------------------------------------
QString Settings::smtpFrom() const
{
    return ini_.stringValue(kSmtpSection, "from");
}

//--------------------------------------------------------------------------------------------------
void Settings::setListenInterface(const QByteArray& section, const QString& iface)
{
    ini_.setStringValue(section, kListenInterfaceKey, iface);
}

//--------------------------------------------------------------------------------------------------
QString Settings::listenInterface(const QByteArray& section) const
{
    return ini_.stringValue(section, kListenInterfaceKey);
}

//--------------------------------------------------------------------------------------------------
void Settings::setWhiteList(const QByteArray& section, const WhiteList& value)
{
    WhiteList result;

    for (const auto& entry : value)
    {
        const QString trimmed_entry = entry.trimmed();

        if (isValidWhiteListEntry(trimmed_entry))
        {
            result.append(trimmed_entry);
        }
        else
        {
            LOG(ERROR) << "Invalid IP address or subnet" << entry << "in section" << section;
        }
    }

    ini_.setStringValue(section, kWhiteListKey, result.join(kWhiteListSeparator));
}

//--------------------------------------------------------------------------------------------------
Settings::WhiteList Settings::whiteList(const QByteArray& section) const
{
    WhiteList result = ini_.stringValue(section, kWhiteListKey)
        .split(kWhiteListSeparator, Qt::SkipEmptyParts);

    auto it = result.begin();
    while (it != result.end())
    {
        *it = it->trimmed();

        if (isValidWhiteListEntry(*it))
        {
            ++it;
        }
        else
        {
            LOG(ERROR) << "Invalid IP address or subnet" << *it << "in section" << section;
            it = result.erase(it);
        }
    }

    return result;
}
