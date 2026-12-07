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

#ifndef COMMON_DESKTOP_UPDATE_SERVER_PRESETS_H
#define COMMON_DESKTOP_UPDATE_SERVER_PRESETS_H

#include <QLatin1StringView>
#include <QString>

class QComboBox;
class QLineEdit;
class QPlainTextEdit;

// The entries of an update server preset combo. The custom entry is always the last one; the
// original Aspia server is not an entry at all - the dialogs have a button of their own for it.
enum UpdateServerPreset
{
    kMainUpdateServerPreset     = 0,
    kMirrorUpdateServerPreset   = 1,
    kCustomUpdateServerPreset   = 2,
    kOriginalUpdateServerPreset = 3,
};

// The public key of the original Aspia update server. The original address itself lives in
// base/build_config.h next to the address of our own server.
inline constexpr QLatin1StringView kOriginalUpdatePublicKey(
    "b3e3f061842f1b29726578e09bcb1c5f13a5e065ce97c3ec53900ebd67cf760a");

// The preset the server address belongs to. The comparison ignores a trailing slash, the case of
// the scheme and host and a default port; an address of neither of our servers is the custom
// entry. The original server is never chosen by an address: it has its own button.
int presetIndexForServer(const QString& server);

// The name a preset goes by on the command line of the elevated helper. Empty for the custom
// entry, which is not applied without a dialog.
QString presetName(int preset);

// The preset with the given command-line name, or -1 when the name is no preset.
int presetIndexFromName(const QString& name);

// The address and the public key (as hex) of a preset. Empty for the custom entry.
QString presetServer(int preset);
QString presetPublicKey(int preset);

// The hex of the public key the mod update files are signed with.
QString modUpdatePublicKeyHex();

// Fills |combo| with the three entries of the dropdown. |combo| is cleared first.
void fillUpdateServerPresetCombo(QComboBox* combo);

// Puts the address and the key of the preset into the fields. The custom entry leaves them alone.
void applyUpdateServerPreset(int preset, QLineEdit* server, QLineEdit* public_key);

// The same for a multi-line key field (the host dialog keeps the combined key there).
void applyUpdateServerPreset(int preset, QLineEdit* server, QPlainTextEdit* public_key);

#endif // COMMON_DESKTOP_UPDATE_SERVER_PRESETS_H
