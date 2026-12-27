/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "fork/fork_plugins.h"

#include "fork/fork_settings.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QRegularExpression>
#include <QtCore/QSaveFile>
#include <map>
#include <set>

namespace Fork::Plugins {
namespace {

constexpr auto kMaxPluginFileBytes = qint64(256 * 1024);

struct LoadedPlugin {
	PluginInfo info;
	std::map<QString, QString> commands;
	std::map<QString, QString> replacements;
};

struct State {
	bool loaded = false;
	std::set<QString> disabledIds;
	std::vector<LoadedPlugin> plugins;
};

State &GetState() {
	static State instance;
	if (!instance.loaded) {
		instance.loaded = true;
		Reload();
	}
	return instance;
}

QString StateFilePath() {
	const auto baseDir = QFileInfo(Fork::Settings::SettingsFilePath()).absolutePath();
	return baseDir + u"/forgram_plugins_state.json"_q;
}

void LoadDisabledState(State &s) {
	s.disabledIds.clear();
	QFile f(StateFilePath());
	if (!f.exists() || f.size() > kMaxPluginFileBytes || !f.open(QIODevice::ReadOnly)) {
		return;
	}
	const auto doc = QJsonDocument::fromJson(f.readAll());
	if (!doc.isObject()) {
		return;
	}
	const auto obj = doc.object();
	for (auto it = obj.begin(); it != obj.end(); ++it) {
		if (!it.value().toBool(true)) {
			s.disabledIds.insert(it.key());
		}
	}
}

void SaveDisabledState(const State &s) {
	QJsonObject obj;
	for (const auto &p : s.plugins) {
		obj.insert(p.info.id, !s.disabledIds.contains(p.info.id));
	}
	for (const auto &id : s.disabledIds) {
		obj.insert(id, false);
	}
	QSaveFile f(StateFilePath());
	if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		return;
	}
	const auto payload = QJsonDocument(obj).toJson(QJsonDocument::Indented);
	if (f.write(payload) != payload.size()) {
		f.cancelWriting();
		return;
	}
	f.commit();
}

void EnsureDefaultSamplePlugin(const QString &dirPath) {
	QDir dir(dirPath);
	if (!dir.exists()) {
		dir.mkpath(u"."_q);
	}
	const auto samplePath = dirPath + u"/forgram_macros.fgplugin.json"_q;
	if (QFile::exists(samplePath)) {
		return;
	}
	QJsonObject commands;
	commands.insert(u".shrug"_q, QString::fromUtf8("¯\\_(ツ)_/¯"));
	commands.insert(u".lenny"_q, QString::fromUtf8("( ͡° ͜ʖ ͡°)"));
	commands.insert(u".forgram"_q, QString::fromUtf8("🌲 Forgram v0.2 — быстрый и приватный клиент Telegram (https://t.me/forgramofficial)"));

	QJsonObject root;
	root.insert(u"id"_q, u"forgram_macros"_q);
	root.insert(u"name"_q, u"Forgram Macros"_q);
	root.insert(u"version"_q, u"1.0.0"_q);
	root.insert(u"author"_q, u"Forgram Team"_q);
	root.insert(u"description"_q, u"Быстрые текстовые команды (.shrug, .lenny, .forgram) в любом чате."_q);
	root.insert(u"commands"_q, commands);

	QSaveFile f(samplePath);
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
		f.commit();
	}
}

QString ExtractPythonMeta(const QString &content, const QString &key) {
	const auto re = QRegularExpression(
		QString(uR"(%1\s*=\s*["']([^"'\r\n]+)["'])"_q).arg(key));
	const auto m = re.match(content);
	return m.hasMatch() ? m.captured(1).trimmed() : QString();
}

std::optional<LoadedPlugin> ParseJsonPlugin(const QString &filePath) {
	QFile f(filePath);
	if (f.size() > kMaxPluginFileBytes || !f.open(QIODevice::ReadOnly)) {
		return std::nullopt;
	}
	const auto doc = QJsonDocument::fromJson(f.readAll());
	if (!doc.isObject()) {
		return std::nullopt;
	}
	const auto obj = doc.object();
	const auto baseName = QFileInfo(filePath).completeBaseName();
	LoadedPlugin p;
	p.info.id = obj.value(u"id"_q).toString(baseName).trimmed();
	if (p.info.id.isEmpty()) {
		p.info.id = baseName;
	}
	p.info.name = obj.value(u"name"_q).toString(p.info.id);
	p.info.version = obj.value(u"version"_q).toString(u"1.0"_q);
	p.info.author = obj.value(u"author"_q).toString(u"Community"_q);
	p.info.description = obj.value(u"description"_q).toString();
	p.info.filePath = filePath;
	p.info.kind = u"forgram"_q;

	const auto cmds = obj.value(u"commands"_q).toObject();
	for (auto it = cmds.begin(); it != cmds.end(); ++it) {
		if (!it.key().isEmpty() && it.value().isString()) {
			p.commands[it.key()] = it.value().toString();
		}
	}
	const auto repls = obj.value(u"replacements"_q).toObject();
	for (auto it = repls.begin(); it != repls.end(); ++it) {
		if (!it.key().isEmpty() && it.value().isString()) {
			p.replacements[it.key()] = it.value().toString();
		}
	}
	return p;
}

std::optional<LoadedPlugin> ParseExteraPluginDescriptor(const QString &filePath) {
	QFile f(filePath);
	if (f.size() > kMaxPluginFileBytes || !f.open(QIODevice::ReadOnly)) {
		return std::nullopt;
	}
	const auto text = QString::fromUtf8(f.readAll());
	const auto baseName = QFileInfo(filePath).completeBaseName();
	LoadedPlugin p;
	p.info.id = ExtractPythonMeta(text, u"__id__"_q);
	if (p.info.id.isEmpty()) {
		p.info.id = baseName;
	}
	p.info.name = ExtractPythonMeta(text, u"__name__"_q);
	if (p.info.name.isEmpty()) {
		p.info.name = p.info.id;
	}
	p.info.version = ExtractPythonMeta(text, u"__version__"_q);
	if (p.info.version.isEmpty()) {
		p.info.version = u"1.0"_q;
	}
	p.info.author = ExtractPythonMeta(text, u"__author__"_q);
	if (p.info.author.isEmpty()) {
		p.info.author = u"exteraGram Plugin"_q;
	}
	p.info.description = ExtractPythonMeta(text, u"__description__"_q);
	if (p.info.description.isEmpty()) {
		p.info.description = u"Совместимый дескриптор .plugin (Python-плагин)."_q;
	}
	p.info.filePath = filePath;
	p.info.kind = u"extera_compat"_q;
	return p;
}

} // namespace

QString PluginsDirPath() {
	const auto baseDir = QFileInfo(Fork::Settings::SettingsFilePath()).absolutePath();
	return baseDir + u"/forgram_plugins"_q;
}

void Reload() {
	auto &s = GetState();
	LoadDisabledState(s);
	s.plugins.clear();

	const auto dirPath = PluginsDirPath();
	EnsureDefaultSamplePlugin(dirPath);

	// Built-in flagship plugin: Local Whisper STT.
	{
		LoadedPlugin whisper;
		whisper.info.id = u"whisper_stt"_q;
		whisper.info.name = u"Whisper STT (Расшифровка ГС)"_q;
		whisper.info.version = u"0.2.0"_q;
		whisper.info.author = u"Forgram Team"_q;
		whisper.info.description = u"Локальная бесплатная расшифровка голосовых и кружочков без Telegram Premium."_q;
		whisper.info.kind = u"builtin"_q;
		whisper.info.enabled = !s.disabledIds.contains(whisper.info.id);
		s.plugins.push_back(std::move(whisper));
	}

	QDir dir(dirPath);
	const auto entries = dir.entryInfoList(
		{ u"*.fgplugin.json"_q, u"*.json"_q, u"*.plugin"_q, u"*.py"_q },
		QDir::Files | QDir::Readable,
		QDir::Name);
	for (const auto &fi : entries) {
		if (fi.isSymLink()) {
			continue;
		}
		std::optional<LoadedPlugin> parsed;
		if (fi.fileName().endsWith(u".json"_q, Qt::CaseInsensitive)) {
			parsed = ParseJsonPlugin(fi.absoluteFilePath());
		} else {
			parsed = ParseExteraPluginDescriptor(fi.absoluteFilePath());
		}
		if (parsed) {
			parsed->info.enabled = !s.disabledIds.contains(parsed->info.id);
			s.plugins.push_back(std::move(*parsed));
		}
	}
}

std::vector<PluginInfo> ListPlugins() {
	const auto &s = GetState();
	std::vector<PluginInfo> out;
	out.reserve(s.plugins.size());
	for (const auto &p : s.plugins) {
		out.push_back(p.info);
	}
	return out;
}

bool IsPluginEnabled(const QString &id) {
	const auto &s = GetState();
	return !s.disabledIds.contains(id);
}

void SetPluginEnabled(const QString &id, bool enabled) {
	auto &s = GetState();
	if (enabled) {
		s.disabledIds.erase(id);
	} else {
		s.disabledIds.insert(id);
	}
	for (auto &p : s.plugins) {
		if (p.info.id == id) {
			p.info.enabled = enabled;
		}
	}
	SaveDisabledState(s);
}

bool InstallPluginFile(const QString &sourcePath, QString *errorOut) {
	if (sourcePath.isEmpty()
		|| sourcePath.startsWith(u"\\\\"_q)
		|| sourcePath.startsWith(u"//"_q)) {
		if (errorOut) *errorOut = u"Недопустимый путь к файлу."_q;
		return false;
	}
	const QFileInfo fi(sourcePath);
	if (!fi.exists() || !fi.isFile() || fi.isSymLink()) {
		if (errorOut) *errorOut = u"Файл плагина не найден."_q;
		return false;
	}
	if (fi.size() <= 0 || fi.size() > kMaxPluginFileBytes) {
		if (errorOut) *errorOut = u"Размер плагина превышает лимит 256 КБ."_q;
		return false;
	}
	const auto name = fi.fileName();
	const auto okExt = name.endsWith(u".fgplugin.json"_q, Qt::CaseInsensitive)
		|| name.endsWith(u".json"_q, Qt::CaseInsensitive)
		|| name.endsWith(u".plugin"_q, Qt::CaseInsensitive)
		|| name.endsWith(u".py"_q, Qt::CaseInsensitive);
	if (!okExt) {
		if (errorOut) *errorOut = u"Поддерживаются форматы .fgplugin.json, .plugin, .py."_q;
		return false;
	}
	const auto dirPath = PluginsDirPath();
	QDir().mkpath(dirPath);
	const auto destPath = dirPath + u"/"_q + name;
	if (QFile::exists(destPath)) {
		QFile::remove(destPath);
	}
	if (!QFile::copy(sourcePath, destPath)) {
		if (errorOut) *errorOut = u"Не удалось скопировать файл плагина."_q;
		return false;
	}
	Reload();
	return true;
}

QString TransformOutgoingText(const QString &text) {
	if (text.isEmpty()) {
		return text;
	}
	const auto &s = GetState();
	auto result = text;
	const auto trimmed = result.trimmed();
	for (const auto &p : s.plugins) {
		if (!p.info.enabled || p.info.kind != u"forgram"_q) {
			continue;
		}
		if (const auto it = p.commands.find(trimmed); it != p.commands.end()) {
			return it->second;
		}
		for (const auto &[from, to] : p.replacements) {
			if (!from.isEmpty()) {
				result.replace(from, to);
			}
		}
	}
	return result;
}

} // namespace Fork::Plugins
