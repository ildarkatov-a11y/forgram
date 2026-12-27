/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QString>
#include <QtCore/QStringList>
#include <vector>

namespace Fork::Plugins {

struct PluginInfo {
	QString id;
	QString name;
	QString version;
	QString author;
	QString description;
	QString filePath;
	QString kind; // "builtin", "forgram", "extera_compat"
	bool enabled = true;
};

[[nodiscard]] QString PluginsDirPath();
void Reload();
[[nodiscard]] std::vector<PluginInfo> ListPlugins();
[[nodiscard]] bool IsPluginEnabled(const QString &id);
void SetPluginEnabled(const QString &id, bool enabled);
[[nodiscard]] bool InstallPluginFile(const QString &sourcePath, QString *errorOut = nullptr);
[[nodiscard]] QString TransformOutgoingText(const QString &text);

} // namespace Fork::Plugins
