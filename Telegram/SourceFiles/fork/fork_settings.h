/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <cstdint>

namespace Fork {

// Lightweight declaration used in hot headers (e.g. data_channel.h)
// without pulling in Qt JSON or RPL headers.
[[nodiscard]] bool IsCustomVerified(uint64_t peerId);
[[nodiscard]] bool IsOfficialVerifiedUsername(const QString &username);

namespace Settings {

[[nodiscard]] bool GhostHideRead();
void SetGhostHideRead(bool enabled);

[[nodiscard]] bool GhostHideTyping();
void SetGhostHideTyping(bool enabled);

[[nodiscard]] bool GhostHideOnline();
void SetGhostHideOnline(bool enabled);

[[nodiscard]] bool SetupCompleted();
void SetSetupCompleted(bool completed);

[[nodiscard]] bool IsCustomVerified(uint64_t peerId);
[[nodiscard]] bool IsOfficialVerifiedUsername(const QString &username);
[[nodiscard]] QString OfficialVerifiedReason(uint64_t peerId, const QString &username = QString());
void SetCustomVerified(uint64_t peerId, bool verified);
void ToggleCustomVerified(uint64_t peerId);

[[nodiscard]] QString CustomBackgroundPath();
void SetCustomBackgroundPath(const QString &path);

[[nodiscard]] QString ThemeStyle();
void SetThemeStyle(const QString &style);
[[nodiscard]] QStringList AvailableThemeStyles();
[[nodiscard]] QString ThemeDisplayName(const QString &style);
[[nodiscard]] QString ThemeFilePath(const QString &style);
[[nodiscard]] QString ThemeBackgroundPath(const QString &style);
[[nodiscard]] QString ThemeAccentColor(const QString &style);

[[nodiscard]] QString IconStyle();
void SetIconStyle(const QString &style);
[[nodiscard]] QStringList AvailableIconStyles();
[[nodiscard]] QString IconDisplayName(const QString &style);
[[nodiscard]] QString IconFilePath(const QString &style);
void ApplyIconStyle(const QString &style);

[[nodiscard]] bool EnhancedAnimations();
void SetEnhancedAnimations(bool enabled);

[[nodiscard]] QString SettingsFilePath();
void Load();
void Save();

} // namespace Settings
} // namespace Fork
