/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "fork/fork_settings.h"

#include "base/flat_set.h"
#include "core/application.h"
#include "data/data_peer_id.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSaveFile>
#include <QtGui/QIcon>
#include <QtWidgets/QApplication>

namespace Fork {
namespace {

struct State {
	bool loaded = false;
	bool ghostHideRead = false;
	bool ghostHideTyping = false;
	bool ghostHideOnline = false;
	bool setupCompleted = false;
	bool enhancedAnimations = true;
	QString customBackgroundPath;
	QString themeStyle = u"aurora"_q;
	QString iconStyle = u"forest"_q;
	base::flat_set<uint64_t> customVerifiedIds;
};

constexpr auto kMaxSettingsBytes = qint64(256 * 1024);
constexpr auto kMaxVerifiedEntries = 5000;

// Built-in official Forgram verified list (visible to all Forgram users).
// Add bare numeric IDs here — NO network requests, 100% open & auditable.
constexpr uint64_t kOfficialVerifiedUsers[] = {
	6786417194ULL, // Создатель Forgram
	1203180825ULL, // Капитанище
};
constexpr uint64_t kOfficialVerifiedChannels[] = {
	0ULL,
};

[[nodiscard]] bool IsOfficialForgramVerified(uint64_t rawPeerId) {
	if (!rawPeerId) {
		return false;
	}
	const auto peerId = PeerId(rawPeerId);
	if (peerIsUser(peerId)) {
		const auto bare = peerToUser(peerId).bare;
		for (const auto id : kOfficialVerifiedUsers) {
			if (id != 0 && id == bare) {
				return true;
			}
		}
	} else if (peerIsChannel(peerId)) {
		const auto bare = peerToChannel(peerId).bare;
		for (const auto id : kOfficialVerifiedChannels) {
			if (id != 0 && id == bare) {
				return true;
			}
		}
	}
	return false;
}

[[nodiscard]] bool IsValidBackgroundPath(const QString &path) {
	if (path.isEmpty() || path.size() > 1024) {
		return false;
	}
	// Block UNC / network share paths on Windows to prevent NTLM hash leaks.
	if (path.startsWith(u"\\\\"_q) || path.startsWith(u"//"_q)) {
		return false;
	}
	const auto info = QFileInfo(path);
	if (!info.exists() || !info.isFile() || info.isSymLink()) {
		return false;
	}
	const auto ext = info.suffix().toLower();
	return (ext == u"png"_q)
		|| (ext == u"jpg"_q)
		|| (ext == u"jpeg"_q)
		|| (ext == u"webp"_q);
}

[[nodiscard]] QString SanitizeIconStyle(const QString &style) {
	const auto allowed = Settings::AvailableIconStyles();
	return allowed.contains(style) ? style : u"forest"_q;
}

[[nodiscard]] QString SanitizeThemeStyle(const QString &style) {
	const auto allowed = Settings::AvailableThemeStyles();
	return allowed.contains(style) ? style : u"aurora"_q;
}

State &GetState() {
	static State instance;
	if (!instance.loaded) {
		instance.loaded = true;
		Settings::Load();
	}
	return instance;
}

} // namespace

bool IsCustomVerified(uint64_t peerId) {
	return Settings::IsCustomVerified(peerId);
}

bool IsOfficialVerifiedUsername(const QString &username) {
	return !username.isEmpty()
		&& (username.compare(u"forgramofficial"_q, Qt::CaseInsensitive) == 0);
}

namespace Settings {

QString SettingsFilePath() {
	const auto dir = cWorkingDir() + u"tdata/"_q;
	QDir().mkpath(dir);
	return dir + u"fork_settings.json"_q;
}

void Load() {
	auto &s = GetState();
	QFile file(SettingsFilePath());
	if (!file.open(QIODevice::ReadOnly)) {
		return;
	}
	if (file.size() > kMaxSettingsBytes) {
		return;
	}
	const auto doc = QJsonDocument::fromJson(file.readAll());
	if (!doc.isObject()) {
		return;
	}
	const auto obj = doc.object();
	s.ghostHideRead = obj.value(u"ghost_hide_read"_q).toBool(false);
	s.ghostHideTyping = obj.value(u"ghost_hide_typing"_q).toBool(false);
	s.ghostHideOnline = obj.value(u"ghost_hide_online"_q).toBool(false);
	s.setupCompleted = obj.value(u"setup_completed"_q).toBool(false);
	s.enhancedAnimations = obj.value(u"enhanced_animations"_q).toBool(true);
	const auto bgPath = obj.value(u"custom_background_path"_q).toString();
	s.customBackgroundPath = IsValidBackgroundPath(bgPath) ? bgPath : QString();
	s.themeStyle = SanitizeThemeStyle(
		obj.value(u"theme_style"_q).toString(u"aurora"_q));
	s.iconStyle = SanitizeIconStyle(
		obj.value(u"icon_style"_q).toString(u"forest"_q));
	s.customVerifiedIds.clear();
	const auto verified = obj.value(u"custom_verified_ids"_q).toArray();
	for (const auto &item : verified) {
		if (s.customVerifiedIds.size() >= kMaxVerifiedEntries) {
			break;
		}
		bool ok = false;
		const auto id = item.toString().toULongLong(&ok);
		if (ok && id != 0) {
			s.customVerifiedIds.emplace(id);
		}
	}
}

void Save() {
	const auto &s = GetState();
	QJsonObject obj;
	obj.insert(u"ghost_hide_read"_q, s.ghostHideRead);
	obj.insert(u"ghost_hide_typing"_q, s.ghostHideTyping);
	obj.insert(u"ghost_hide_online"_q, s.ghostHideOnline);
	obj.insert(u"setup_completed"_q, s.setupCompleted);
	obj.insert(u"enhanced_animations"_q, s.enhancedAnimations);
	obj.insert(u"custom_background_path"_q, s.customBackgroundPath);
	obj.insert(u"theme_style"_q, SanitizeThemeStyle(s.themeStyle));
	obj.insert(u"icon_style"_q, SanitizeIconStyle(s.iconStyle));
	QJsonArray verified;
	for (const auto id : s.customVerifiedIds) {
		verified.append(QString::number(id));
	}
	obj.insert(u"custom_verified_ids"_q, verified);

	QSaveFile file(SettingsFilePath());
	if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
		return;
	}
	const auto payload = QJsonDocument(obj).toJson(QJsonDocument::Indented);
	if (file.write(payload) != payload.size()) {
		file.cancelWriting();
		return;
	}
	file.commit();
}

bool GhostHideRead() { return GetState().ghostHideRead; }
void SetGhostHideRead(bool enabled) {
	auto &s = GetState();
	if (s.ghostHideRead != enabled) { s.ghostHideRead = enabled; Save(); }
}

bool GhostHideTyping() { return GetState().ghostHideTyping; }
void SetGhostHideTyping(bool enabled) {
	auto &s = GetState();
	if (s.ghostHideTyping != enabled) { s.ghostHideTyping = enabled; Save(); }
}

bool GhostHideOnline() { return GetState().ghostHideOnline; }
void SetGhostHideOnline(bool enabled) {
	auto &s = GetState();
	if (s.ghostHideOnline != enabled) { s.ghostHideOnline = enabled; Save(); }
}

bool SetupCompleted() { return GetState().setupCompleted; }
void SetSetupCompleted(bool completed) {
	auto &s = GetState();
	if (s.setupCompleted != completed) { s.setupCompleted = completed; Save(); }
}

bool IsCustomVerified(uint64_t peerId) {
	if (!peerId) {
		return false;
	}
	if (IsOfficialForgramVerified(peerId)) {
		return true;
	}
	return GetState().customVerifiedIds.contains(peerId);
}

QString OfficialVerifiedReason(uint64_t rawPeerId, const QString &username) {
	if (!username.isEmpty()
		&& username.compare(u"forgramofficial"_q, Qt::CaseInsensitive) == 0) {
		return u"Официальный канал Forgram — новости, релизы и обновления клиента."_q;
	}
	if (!rawPeerId) {
		return QString();
	}
	const auto peerId = PeerId(rawPeerId);
	if (peerIsUser(peerId)) {
		const auto bare = peerToUser(peerId).bare;
		if (bare == 6786417194ULL) {
			return u"Создатель Forgram — официальный разработчик клиента."_q;
		}
		if (bare == 1203180825ULL) {
			return u"Официальный участник и аудитор сообщества Forgram."_q;
		}
	}
	if (GetState().customVerifiedIds.contains(rawPeerId)) {
		return u"Локальная галочка Forgram (добавлена вами в настройках чата)."_q;
	}
	return QString();
}

void SetCustomVerified(uint64_t peerId, bool verified) {
	if (!peerId) {
		return;
	}
	auto &s = GetState();
	const auto changed = verified
		? s.customVerifiedIds.emplace(peerId).second
		: s.customVerifiedIds.remove(peerId);
	if (changed) {
		Save();
	}
}

void ToggleCustomVerified(uint64_t peerId) {
	SetCustomVerified(peerId, !IsCustomVerified(peerId));
}

QString CustomBackgroundPath() { return GetState().customBackgroundPath; }
void SetCustomBackgroundPath(const QString &path) {
	auto &s = GetState();
	const auto clean = path.isEmpty()
		? QString()
		: (IsValidBackgroundPath(path) ? path : QString());
	if (!path.isEmpty() && clean.isEmpty()) {
		return;
	}
	if (s.customBackgroundPath != clean) {
		s.customBackgroundPath = clean;
		Save();
	}
}

QStringList AvailableThemeStyles() {
	return {
		u"aurora"_q,
		u"misty_pines"_q,
		u"golden_dusk"_q,
		u"moonlit_ridge"_q,
		u"morning_mist"_q,
		u"tokyo_night"_q,
		u"catppuccin_mocha"_q,
		u"dracula"_q,
		u"amethyst"_q,
		u"graphite"_q,
		u"rose"_q,
		u"frost"_q,
	};
}

QString ThemeDisplayName(const QString &style) {
	if (style == u"morning_mist"_q) return u"Утренний туман (светлая)"_q;
	if (style == u"tokyo_night"_q) return u"Tokyo Night"_q;
	if (style == u"catppuccin_mocha"_q) return u"Catppuccin Mocha"_q;
	if (style == u"dracula"_q) return u"Dracula Velvet"_q;
	if (style == u"amethyst"_q) return u"Аметист"_q;
	if (style == u"graphite"_q) return u"Графит"_q;
	if (style == u"rose"_q) return u"Рассвет"_q;
	if (style == u"frost"_q) return u"Иней"_q;
	if (style == u"misty_pines"_q) return u"Хвойный туман (изумруд)"_q;
	if (style == u"golden_dusk"_q) return u"Закатный лес (янтарь)"_q;
	if (style == u"moonlit_ridge"_q) return u"Лунный хребет (синий)"_q;
	return u"Северное сияние (Aurora)"_q;
}

QString ThemeFilePath(const QString &style) {
	const auto safeStyle = SanitizeThemeStyle(style);
	const auto fileName = safeStyle + u".tdesktop-theme"_q;
	const auto appDir = QCoreApplication::applicationDirPath();
	const auto candidates = QStringList{
		appDir + u"/forgram_themes/"_q + fileName,
		cWorkingDir() + u"tdata/forgram_themes/"_q + fileName,
		appDir + u"/../Telegram/Resources/art/forgram_themes/"_q + fileName,
		appDir + u"/../../Telegram/Resources/art/forgram_themes/"_q + fileName,
	};
	for (const auto &path : candidates) {
		if (QFile::exists(path)) {
			return path;
		}
	}
	return QString();
}

QString ThemeAccentColor(const QString &style) {
	if (style == u"morning_mist"_q) return u"#0d9468"_q;
	if (style == u"tokyo_night"_q) return u"#7aa2f7"_q;
	if (style == u"catppuccin_mocha"_q) return u"#cba6f7"_q;
	if (style == u"dracula"_q) return u"#bd93f9"_q;
	if (style == u"misty_pines"_q) return u"#89cb9a"_q;
	if (style == u"golden_dusk"_q) return u"#edb270"_q;
	if (style == u"moonlit_ridge"_q) return u"#8cbaff"_q;
	if (style == u"amethyst"_q) return u"#c4a0f4"_q;
	if (style == u"graphite"_q) return u"#b4c6cc"_q;
	if (style == u"rose"_q) return u"#f2a4b7"_q;
	if (style == u"frost"_q) return u"#8edbd9"_q;
	return u"#51dfb1"_q;
}

QString ThemeBackgroundPath(const QString &style) {
	const auto fileName = (style == u"misty_pines"_q)
		? u"misty_pines.png"_q
		: (style == u"golden_dusk"_q)
		? u"golden_dusk.png"_q
		: (style == u"moonlit_ridge"_q)
		? u"moonlit_ridge.png"_q
		: (style == u"aurora"_q)
		? u"night_aurora.png"_q
		: (style + u".png"_q);
	const auto appDir = QCoreApplication::applicationDirPath();
	const auto candidates = QStringList{
		appDir + u"/forgram_wallpapers/"_q + fileName,
		cWorkingDir() + u"tdata/forgram_wallpapers/"_q + fileName,
		appDir + u"/../Telegram/Resources/art/forgram_wallpapers/"_q + fileName,
		appDir + u"/../../Telegram/Resources/art/forgram_wallpapers/"_q + fileName,
	};
	for (const auto &path : candidates) {
		if (QFile::exists(path)) {
			return path;
		}
	}
	return QString();
}

QString ThemeStyle() { return GetState().themeStyle; }
void SetThemeStyle(const QString &style) {
	auto &s = GetState();
	const auto safeStyle = SanitizeThemeStyle(style);
	if (s.themeStyle != safeStyle) {
		s.themeStyle = safeStyle;
		Save();
	}
}

bool EnhancedAnimations() { return GetState().enhancedAnimations; }
void SetEnhancedAnimations(bool enabled) {
	auto &s = GetState();
	if (s.enhancedAnimations != enabled) { s.enhancedAnimations = enabled; Save(); }
}

QStringList AvailableIconStyles() {
	return {
		u"forest"_q,
		u"midnight"_q,
		u"crimson"_q,
		u"amethyst"_q,
		u"amber"_q,
		u"frost"_q,
	};
}

QString IconDisplayName(const QString &style) {
	if (style == u"midnight"_q) return u"Midnight (синяя)"_q;
	if (style == u"crimson"_q) return u"Crimson (рубиновая)"_q;
	if (style == u"amethyst"_q) return u"Amethyst (фиолетовая)"_q;
	if (style == u"amber"_q) return u"Amber (золотая)"_q;
	if (style == u"frost"_q) return u"Frost (светлая)"_q;
	return u"Forest (изумрудная)"_q;
}

QString IconFilePath(const QString &style) {
	const auto safeStyle = SanitizeIconStyle(style);
	const auto fileName = safeStyle + u"_256.png"_q;
	const auto appDir = QCoreApplication::applicationDirPath();
	const auto candidates = QStringList{
		appDir + u"/forgram_icons/"_q + fileName,
		cWorkingDir() + u"tdata/forgram_icons/"_q + fileName,
		appDir + u"/../Telegram/Resources/art/forgram_icons/"_q + fileName,
		appDir + u"/../../Telegram/Resources/art/forgram_icons/"_q + fileName,
	};
	for (const auto &path : candidates) {
		if (QFile::exists(path)) {
			return path;
		}
	}
	return QString();
}

void ApplyIconStyle(const QString &style) {
	const auto path = IconFilePath(SanitizeIconStyle(style));
	if (!path.isEmpty()) {
		QApplication::setWindowIcon(QIcon(path));
	}
}

QString IconStyle() { return GetState().iconStyle; }
void SetIconStyle(const QString &style) {
	auto &s = GetState();
	const auto safeStyle = SanitizeIconStyle(style);
	if (s.iconStyle != safeStyle) {
		s.iconStyle = safeStyle;
		Save();
		ApplyIconStyle(safeStyle);
	}
}

} // namespace Settings
} // namespace Fork
