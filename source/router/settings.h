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

#ifndef ROUTER_SETTINGS_H
#define ROUTER_SETTINGS_H

#include <QByteArray>
#include <QStringList>

#include "base/ini_file.h"

class SecureByteArray;
class SecureString;

class Settings
{
public:
    Settings();
    ~Settings();

    // The configuration of the running router, shared by every thread.
    static void load();
    static const Settings& instance();

    QString filePath();

    bool isEmpty() const;
    bool hasError() const;
    void reset();
    bool sync();

    void setHostPort(quint16 port);
    quint16 hostPort() const;

    void setClientPort(quint16 port);
    quint16 clientPort() const;

    void setRelayPort(quint16 port);
    quint16 relayPort() const;

    // The address a listener binds to. Empty means every interface.
    void setClientListenInterface(const QString& iface);
    QString clientListenInterface() const;

    void setHostListenInterface(const QString& iface);
    QString hostListenInterface() const;

    void setRelayListenInterface(const QString& iface);
    QString relayListenInterface() const;

    void setStunListenInterface(const QString& iface);
    QString stunListenInterface() const;

    void setHostPrivateKey(const SecureByteArray& private_key);
    std::optional<SecureByteArray> hostPrivateKey() const;

    void setClientMlkemSeed(const SecureByteArray& seed);
    std::optional<SecureByteArray> clientMlkemSeed() const;

    void setHostMlkemSeed(const SecureByteArray& seed);
    std::optional<SecureByteArray> hostMlkemSeed() const;

    void setRelayMlkemSeed(const SecureByteArray& seed);
    std::optional<SecureByteArray> relayMlkemSeed() const;

    using WhiteList = QStringList;

    void setClientWhiteList(const WhiteList& list);
    WhiteList clientWhiteList() const;

    void setHostWhiteList(const WhiteList& list);
    WhiteList hostWhiteList() const;

    void setRelayWhiteList(const WhiteList& list);
    WhiteList relayWhiteList() const;

    void setSeedKey(const QByteArray& seed_key);
    QByteArray seedKey() const;

    void setEnableStun(bool enable);
    bool isStunEnabled() const;

    // Whether the second factor is asked on top of the password, separately for the
    // administrator, the manager and the operator. All three default to true: a configuration
    // that never mentioned them keeps the accounts protected.
    void setTwoFactorForAdmin(bool enabled);
    bool isTwoFactorForAdminEnabled() const;

    void setTwoFactorForManager(bool enabled);
    bool isTwoFactorForManagerEnabled() const;

    void setTwoFactorForOperator(bool enabled);
    bool isTwoFactorForOperatorEnabled() const;

    // The value for one role, given as the proto::router::SessionType that carries it. A role
    // this build does not know is answered as protected.
    bool isTwoFactorEnabledFor(quint32 session_type) const;

    // Whether the client and relay listeners answer the legacy handshake (SRP with handshake
    // version 0), which is what 3.6.x peers speak. Off by default: a router that never mentioned
    // the key keeps the modern handshake only, and an operator who needs the transition writes
    // "allow_legacy_handshake = true" into the [router] section.
    void setAllowLegacyHandshake(bool enable);
    bool allowLegacyHandshake() const;

    void setStunPort(quint16 port);
    quint16 stunPort() const;

    void setAccessLogDays(quint16 days);
    quint16 accessLogDays() const;

    void setDeviceTokenDays(quint16 days);
    quint16 deviceTokenDays() const;

    enum class SmtpSecurity { NONE, STARTTLS, TLS };

    void setSmtpServer(const QString& server);
    QString smtpServer() const;

    void setSmtpPort(quint16 port);
    quint16 smtpPort() const;

    void setSmtpSecurity(SmtpSecurity security);
    SmtpSecurity smtpSecurity() const;

    void setSmtpUser(const QString& user);
    QString smtpUser() const;

    void setSmtpPassword(const SecureString& password);
    SecureString smtpPassword() const;

    void setSmtpFrom(const QString& address);
    QString smtpFrom() const;

private:
    void setListenInterface(const QByteArray& section, const QString& iface);
    QString listenInterface(const QByteArray& section) const;

    void setWhiteList(const QByteArray& section, const WhiteList& value);
    WhiteList whiteList(const QByteArray& section) const;

    // Writes the keys the getters know about but the file does not mention, each with the value
    // the getter returns for it. Called by load() once the file is read. A file that does not
    // exist yet is left alone: --create-config writes it, and it writes the secrets too.
    void fillMissingKeys();

    IniFile ini_;
};

#endif // ROUTER_SETTINGS_H
