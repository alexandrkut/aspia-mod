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

#include <gtest/gtest.h>

#include "base/build_config.h"

//--------------------------------------------------------------------------------------------------
TEST(UpdateServerPresetsTest, MainServerIsRecognized)
{
    EXPECT_EQ(presetIndexForServer(QString::fromLatin1(kUpdateServer)), kMainUpdateServerPreset);
}

//--------------------------------------------------------------------------------------------------
TEST(UpdateServerPresetsTest, MirrorIsRecognized)
{
    EXPECT_EQ(presetIndexForServer(QString::fromLatin1(kMirrorUpdateServer)),
              kMirrorUpdateServerPreset);
}

//--------------------------------------------------------------------------------------------------
// A trailing slash is what the dialogs and the settings files add and drop freely; it must not
// turn a preset into a custom address.
TEST(UpdateServerPresetsTest, TrailingSlashDoesNotMatter)
{
    const QString main = QString::fromLatin1(kUpdateServer);
    const QString mirror = QString::fromLatin1(kMirrorUpdateServer);

    EXPECT_EQ(presetIndexForServer(main + u'/'), kMainUpdateServerPreset);
    EXPECT_EQ(presetIndexForServer(mirror + u'/'), kMirrorUpdateServerPreset);

    // The other direction: a stored address with a slash is compared with the preset without it.
    EXPECT_EQ(presetIndexForServer(main + u"//"), kMainUpdateServerPreset);
}

//--------------------------------------------------------------------------------------------------
TEST(UpdateServerPresetsTest, CustomServerIsCustom)
{
    EXPECT_EQ(presetIndexForServer(QStringLiteral("https://example.com/updates")),
              kCustomUpdateServerPreset);
    EXPECT_EQ(presetIndexForServer(QStringLiteral("https://aspia.kn1ght.ru:9999/updates")),
              kCustomUpdateServerPreset);
    EXPECT_EQ(presetIndexForServer(QStringLiteral("https://aspia.kn1ght.ru:8888/other")),
              kCustomUpdateServerPreset);
    EXPECT_EQ(presetIndexForServer(QString()), kCustomUpdateServerPreset);
}

//--------------------------------------------------------------------------------------------------
TEST(UpdateServerPresetsTest, OriginalServerIsNotAnAddressPreset)
{
    // The original server has a button of its own; an address match never selects it.
    EXPECT_EQ(presetIndexForServer(QString::fromLatin1(kOriginalUpdateServer)),
              kCustomUpdateServerPreset);
}

//--------------------------------------------------------------------------------------------------
TEST(UpdateServerPresetsTest, PresetNamesRoundTrip)
{
    for (int preset : { kMainUpdateServerPreset, kMirrorUpdateServerPreset,
                        kOriginalUpdateServerPreset })
    {
        EXPECT_EQ(presetIndexFromName(presetName(preset)), preset);
    }

    EXPECT_EQ(presetIndexFromName(QString()), -1);
    EXPECT_EQ(presetIndexFromName(QStringLiteral("custom")), -1);
}

//--------------------------------------------------------------------------------------------------
TEST(UpdateServerPresetsTest, OriginalKeyIsValidHex)
{
    const QString key = QString::fromLatin1(kOriginalUpdatePublicKey);
    EXPECT_EQ(key.size(), 64);

    const QByteArray bytes = QByteArray::fromHex(key.toLatin1());
    EXPECT_EQ(bytes.size(), 32);
    EXPECT_EQ(bytes.toHex(), key.toLatin1());
}

//--------------------------------------------------------------------------------------------------
TEST(UpdateServerPresetsTest, ModKeyIsValidHex)
{
    const QString key = modUpdatePublicKeyHex();
    EXPECT_EQ(key.size(), 64);

    const QByteArray bytes = QByteArray::fromHex(key.toLatin1());
    EXPECT_EQ(bytes.size(), 32);
    EXPECT_EQ(bytes.toHex(), key.toLatin1());
}
