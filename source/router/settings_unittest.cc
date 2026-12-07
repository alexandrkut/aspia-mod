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

#include <QFile>
#include <QTemporaryDir>

#include <gtest/gtest.h>

#include "base/crypto/secure_byte_array.h"
#include "proto/router.h"

class RouterSettingsTest : public testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_TRUE(temp_dir_.isValid());
        file_path_ = temp_dir_.path() + "/router.conf";
        qputenv("ASPIA_ROUTER_CONFIG_FILE", file_path_.toLocal8Bit());
    }

    void TearDown() override
    {
        qunsetenv("ASPIA_ROUTER_CONFIG_FILE");
    }

    void writeConfig(const QByteArray& content)
    {
        QFile file(file_path_);
        ASSERT_TRUE(file.open(QFile::WriteOnly));
        ASSERT_EQ(file.write(content), content.size());
    }

    QTemporaryDir temp_dir_;
    QString file_path_;
};

//--------------------------------------------------------------------------------------------------
// A configuration written before the access log existed keeps the entries for the default period.
TEST_F(RouterSettingsTest, AccessLogDaysDefaultToFortyFive)
{
    EXPECT_EQ(Settings().accessLogDays(), 45);
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, AccessLogDaysReadBack)
{
    {
        Settings settings;
        settings.setAccessLogDays(30);
        ASSERT_TRUE(settings.sync());
    }

    EXPECT_EQ(Settings().accessLogDays(), 30);
}

//--------------------------------------------------------------------------------------------------
// --create-config writes the key with its default, so an administrator finds it in the file.
TEST_F(RouterSettingsTest, ResetWritesTheDefaultAccessLogDays)
{
    {
        Settings settings;
        settings.setAccessLogDays(30);
        settings.reset();
        ASSERT_TRUE(settings.sync());
    }

    EXPECT_EQ(Settings().accessLogDays(), 45);

    QFile file(file_path_);
    ASSERT_TRUE(file.open(QFile::ReadOnly));
    EXPECT_TRUE(file.readAll().contains("access_log_days"));
}

//--------------------------------------------------------------------------------------------------
// A wrong number in the file does not stop the router. It is taken as the nearest bound of the range.
TEST_F(RouterSettingsTest, AccessLogDaysOutOfRangeAreClamped)
{
    const struct { const char* value; quint16 days; } kCases[] = {
        { "0", 1 },
        { "-5", 1 },
        { "1", 1 },
        { "365", 365 },
        { "366", 365 },
        { "100000", 365 }
    };

    for (const auto& test_case : kCases)
    {
        writeConfig(QByteArray("[router]\naccess_log_days=") + test_case.value + "\n");
        EXPECT_EQ(Settings().accessLogDays(), test_case.days) << test_case.value;
    }
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, AccessLogDaysThatAreNotANumberAreTheDefault)
{
    writeConfig("[router]\naccess_log_days=abc\n");
    EXPECT_EQ(Settings().accessLogDays(), 45);
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, DeviceTokenDaysDefaultToFourteen)
{
    EXPECT_EQ(Settings().deviceTokenDays(), 14);
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, DeviceTokenDaysReadBack)
{
    {
        Settings settings;
        settings.setDeviceTokenDays(30);
        ASSERT_TRUE(settings.sync());
    }

    EXPECT_EQ(Settings().deviceTokenDays(), 30);
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, ResetWritesTheDefaultDeviceTokenDays)
{
    {
        Settings settings;
        settings.setDeviceTokenDays(30);
        settings.reset();
        ASSERT_TRUE(settings.sync());
    }

    EXPECT_EQ(Settings().deviceTokenDays(), 14);

    QFile file(file_path_);
    ASSERT_TRUE(file.open(QFile::ReadOnly));
    EXPECT_TRUE(file.readAll().contains("device_token_days"));
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, DeviceTokenDaysOutOfRangeAreClamped)
{
    const struct { const char* value; quint16 days; } kCases[] = {
        { "0", 1 },
        { "-5", 1 },
        { "1", 1 },
        { "365", 365 },
        { "366", 365 },
        { "100000", 365 }
    };

    for (const auto& test_case : kCases)
    {
        writeConfig(QByteArray("[router]\ndevice_token_days=") + test_case.value + "\n");
        EXPECT_EQ(Settings().deviceTokenDays(), test_case.days) << test_case.value;
    }
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, DeviceTokenDaysThatAreNotANumberAreTheDefault)
{
    writeConfig("[router]\ndevice_token_days=abc\n");
    EXPECT_EQ(Settings().deviceTokenDays(), 14);
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, InstanceKeepsWhatLoadRead)
{
    {
        Settings settings;
        settings.setAccessLogDays(30);
        ASSERT_TRUE(settings.sync());
    }

    Settings::load();
    EXPECT_EQ(Settings::instance().accessLogDays(), 30);

    {
        Settings settings;
        settings.setAccessLogDays(60);
        ASSERT_TRUE(settings.sync());
    }

    EXPECT_EQ(Settings::instance().accessLogDays(), 30);

    Settings::load();
    EXPECT_EQ(Settings::instance().accessLogDays(), 60);
}

//--------------------------------------------------------------------------------------------------
// --create-config writes the section with an empty server, so the emails stay off until an
// administrator fills it in.
TEST_F(RouterSettingsTest, ResetWritesTheSmtpDefaults)
{
    {
        Settings settings;
        settings.reset();
        ASSERT_TRUE(settings.sync());
    }

    Settings settings;
    EXPECT_TRUE(settings.smtpServer().isEmpty());
    EXPECT_EQ(settings.smtpPort(), 587);
    EXPECT_EQ(settings.smtpSecurity(), Settings::SmtpSecurity::STARTTLS);

    QFile file(file_path_);
    ASSERT_TRUE(file.open(QFile::ReadOnly));
    EXPECT_TRUE(file.readAll().contains("[smtp]"));
}

//--------------------------------------------------------------------------------------------------
TEST_F(RouterSettingsTest, SmtpSecurityReadBack)
{
    const struct { const char* value; Settings::SmtpSecurity security; } kCases[] = {
        { "none", Settings::SmtpSecurity::NONE },
        { "starttls", Settings::SmtpSecurity::STARTTLS },
        { "tls", Settings::SmtpSecurity::TLS },
        { "ssl", Settings::SmtpSecurity::STARTTLS },
        { "", Settings::SmtpSecurity::STARTTLS }
    };

    for (const auto& test_case : kCases)
    {
        writeConfig(QByteArray("[smtp]\nsecurity=") + test_case.value + "\n");
        EXPECT_EQ(Settings().smtpSecurity(), test_case.security) << test_case.value;
    }
}

//--------------------------------------------------------------------------------------------------
// The three switches are independent: switching one role off must not carry the other two with it.
TEST_F(RouterSettingsTest, TwoFactorRolesAreSwitchedOffOneByOne)
{
    writeConfig("[router]\ntwo_factor_manager=false\n");

    const Settings settings;

    EXPECT_TRUE(settings.isTwoFactorForAdminEnabled());
    EXPECT_FALSE(settings.isTwoFactorForManagerEnabled());
    EXPECT_TRUE(settings.isTwoFactorForOperatorEnabled());

    writeConfig("[router]\ntwo_factor_admin=false\ntwo_factor_operator=false\n");

    const Settings second;

    EXPECT_FALSE(second.isTwoFactorForAdminEnabled());
    EXPECT_TRUE(second.isTwoFactorForManagerEnabled());
    EXPECT_FALSE(second.isTwoFactorForOperatorEnabled());
}

//--------------------------------------------------------------------------------------------------
// Both the hand written spelling and the 1/0 the ini writer produces have to mean the same thing.
TEST_F(RouterSettingsTest, TwoFactorValuesAreReadInBothSpellings)
{
    writeConfig("[router]\ntwo_factor_admin=true\ntwo_factor_manager=0\n"
                "two_factor_operator=false\n");

    const Settings settings;

    EXPECT_TRUE(settings.isTwoFactorForAdminEnabled());
    EXPECT_FALSE(settings.isTwoFactorForManagerEnabled());
    EXPECT_FALSE(settings.isTwoFactorForOperatorEnabled());
}

//--------------------------------------------------------------------------------------------------
// A value that is neither true nor false is not a request to let anybody in.
TEST_F(RouterSettingsTest, UnreadableTwoFactorValueKeepsTheRoleProtected)
{
    writeConfig("[router]\ntwo_factor_admin=yes\ntwo_factor_manager=\ntwo_factor_operator=2\n");

    const Settings settings;

    EXPECT_TRUE(settings.isTwoFactorForAdminEnabled());
    EXPECT_TRUE(settings.isTwoFactorForManagerEnabled());
    EXPECT_TRUE(settings.isTwoFactorForOperatorEnabled());
}

//--------------------------------------------------------------------------------------------------
// The role a session opens as is the value the switch is looked up by.
TEST_F(RouterSettingsTest, TheSessionRoleDecidesTheTwoFactorValue)
{
    writeConfig("[router]\ntwo_factor_operator=false\n");

    const Settings settings;

    EXPECT_TRUE(settings.isTwoFactorEnabledFor(proto::router::SESSION_TYPE_ADMIN));
    EXPECT_TRUE(settings.isTwoFactorEnabledFor(proto::router::SESSION_TYPE_MANAGER));
    EXPECT_FALSE(settings.isTwoFactorEnabledFor(proto::router::SESSION_TYPE_OPERATOR));
}

//--------------------------------------------------------------------------------------------------
// A role this build does not name keeps its second factor.
TEST_F(RouterSettingsTest, UnknownRoleKeepsTheSecondFactor)
{
    const Settings settings;

    EXPECT_TRUE(settings.isTwoFactorEnabledFor(proto::router::SESSION_TYPE_UNKNOWN));
    EXPECT_TRUE(settings.isTwoFactorEnabledFor(9999));
}

//--------------------------------------------------------------------------------------------------
// What the router writes has to be what it reads back.
TEST_F(RouterSettingsTest, WrittenTwoFactorValuesAreReadBack)
{
    {
        Settings settings;
        settings.setTwoFactorForAdmin(false);
        settings.setTwoFactorForManager(true);
        settings.setTwoFactorForOperator(false);
        ASSERT_TRUE(settings.sync());
    }

    const Settings reread;

    EXPECT_FALSE(reread.isTwoFactorForAdminEnabled());
    EXPECT_TRUE(reread.isTwoFactorForManagerEnabled());
    EXPECT_FALSE(reread.isTwoFactorForOperatorEnabled());
}

//--------------------------------------------------------------------------------------------------
// A fresh configuration carries the protected values for every role.
TEST_F(RouterSettingsTest, FreshConfigurationProtectsEveryRole)
{
    {
        Settings settings;
        settings.reset();
        ASSERT_TRUE(settings.sync());
    }

    const Settings reread;

    EXPECT_TRUE(reread.isTwoFactorForAdminEnabled());
    EXPECT_TRUE(reread.isTwoFactorForManagerEnabled());
    EXPECT_TRUE(reread.isTwoFactorForOperatorEnabled());
}

//--------------------------------------------------------------------------------------------------
// The three keys have to be present in the file the router writes itself.
TEST_F(RouterSettingsTest, ResetWritesTheThreeTwoFactorKeysIntoTheFile)
{
    {
        Settings settings;
        settings.reset();
        ASSERT_TRUE(settings.sync());
    }

    QFile file(file_path_);
    ASSERT_TRUE(file.open(QIODevice::ReadOnly));
    const QString written = QString::fromUtf8(file.readAll());

    EXPECT_TRUE(written.contains(QStringLiteral("two_factor_admin")));
    EXPECT_TRUE(written.contains(QStringLiteral("two_factor_manager")));
    EXPECT_TRUE(written.contains(QStringLiteral("two_factor_operator")));

    EXPECT_TRUE(Settings().isTwoFactorEnabledFor(proto::router::SESSION_TYPE_ADMIN));
    EXPECT_TRUE(Settings().isTwoFactorEnabledFor(proto::router::SESSION_TYPE_MANAGER));
    EXPECT_TRUE(Settings().isTwoFactorEnabledFor(proto::router::SESSION_TYPE_OPERATOR));
}

//--------------------------------------------------------------------------------------------------
// A configuration written before the key existed keeps the modern handshake only.
TEST_F(RouterSettingsTest, LegacyHandshakeIsOffByDefault)
{
    EXPECT_FALSE(Settings().allowLegacyHandshake());
}

//--------------------------------------------------------------------------------------------------
// What the router writes has to be what it reads back, in both directions.
TEST_F(RouterSettingsTest, LegacyHandshakeReadBack)
{
    {
        Settings settings;
        settings.setAllowLegacyHandshake(true);
        ASSERT_TRUE(settings.sync());
    }

    EXPECT_TRUE(Settings().allowLegacyHandshake());

    writeConfig("[router]\nallow_legacy_handshake=false\n");
    EXPECT_FALSE(Settings().allowLegacyHandshake());

    writeConfig("[router]\nallow_legacy_handshake=true\n");
    EXPECT_TRUE(Settings().allowLegacyHandshake());
}

//--------------------------------------------------------------------------------------------------
// --create-config writes the key with its default, so an operator finds it in the file.
TEST_F(RouterSettingsTest, ResetWritesTheLegacyHandshakeKey)
{
    {
        Settings settings;
        settings.setAllowLegacyHandshake(true);
        settings.reset();
        ASSERT_TRUE(settings.sync());
    }

    EXPECT_FALSE(Settings().allowLegacyHandshake());

    QFile file(file_path_);
    ASSERT_TRUE(file.open(QFile::ReadOnly));
    EXPECT_TRUE(file.readAll().contains("allow_legacy_handshake"));
}

//--------------------------------------------------------------------------------------------------
// The seeds of hosts, relays and clients are kept apart, in the sections of their own.

TEST_F(RouterSettingsTest, MlkemSeedsReadBack)
{
    const SecureByteArray host_seed(QByteArray(64, '\x01'));
    const SecureByteArray relay_seed(QByteArray(64, '\x02'));
    const SecureByteArray client_seed(QByteArray(64, '\x03'));

    {
        Settings settings;
        settings.setHostMlkemSeed(host_seed);
        settings.setRelayMlkemSeed(relay_seed);
        settings.setClientMlkemSeed(client_seed);
        ASSERT_TRUE(settings.sync());
    }

    Settings settings;
    EXPECT_TRUE(settings.hostMlkemSeed() == host_seed);
    EXPECT_TRUE(settings.relayMlkemSeed() == relay_seed);
    EXPECT_TRUE(settings.clientMlkemSeed() == client_seed);
}

//--------------------------------------------------------------------------------------------------
// A host key that does not read is not a missing one.
TEST_F(RouterSettingsTest, DamagedHostPrivateKeyIsNotMissing)
{
    writeConfig(QByteArray("[host]\nprivate_key=\n"));
    EXPECT_FALSE(Settings().hostPrivateKey().has_value());

    writeConfig(QByteArray("[host]\nprivate_key=0123456789abcdeg\n"));

    const std::optional<SecureByteArray> private_key = Settings().hostPrivateKey();
    ASSERT_TRUE(private_key.has_value());
    EXPECT_TRUE(private_key->isEmpty());
}
