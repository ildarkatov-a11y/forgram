/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "settings/sections/settings_forgram.h"

#include "core/application.h"
#include "settings/sections/settings_chat.h"
#include "settings/sections/settings_folders.h"
#include "ui/painter.h"
#include "ui/widgets/discrete_sliders.h"
#include "ui/widgets/fields/input_field.h"
#include "ui/wrap/slide_wrap.h"
#include "styles/style_forgram.h"
#include <QtGui/QPainterPath>
#include <QtGui/QLinearGradient>
#include "data/data_wall_paper.h"
#include "fork/fork_settings.h"
#include "fork/fork_plugins.h"
#include "fork/fork_whisper.h"
#include <QtCore/QUrl>
#include <QtGui/QDesktopServices>
#include "settings/settings_common.h"
#include "settings/settings_common_session.h"
#include "ui/boxes/confirm_box.h"
#include "ui/layers/generic_box.h"
#include "ui/vertical_list.h"
#include "ui/widgets/buttons.h"
#include "ui/widgets/labels.h"
#include "ui/wrap/vertical_layout.h"
#include "window/themes/window_theme.h"
#include "window/window_session_controller.h"
#include "styles/style_layers.h"
#include "styles/style_menu_icons.h"
#include "styles/style_settings.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtGui/QImage>
#include <QtGui/QPixmap>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLabel>

namespace Settings {
namespace {

void ApplyCustomWallpaperNow(const QString &path) {
	if (path.isEmpty() || !QFile::exists(path)) {
		return;
	}
	QImage img(path);
	if (!img.isNull()) {
		Window::Theme::Background()->set(Data::CustomWallPaper(), std::move(img));
	}
}

class StudioBanner final : public Ui::RpWidget {
public:
	StudioBanner(QWidget *parent) : RpWidget(parent)
	, _background(Fork::Settings::ThemeBackgroundPath(u"aurora"_q))
	, _icon(Fork::Settings::IconFilePath(u"forest"_q)) {
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return st::forgramStudioBannerHeight;
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto radius = st::forgramStudioRadius;
		const auto bounds = QRectF(rect());
		auto clip = QPainterPath();
		clip.addRoundedRect(bounds, radius, radius);
		p.setClipPath(clip);
		p.fillRect(rect(), st::windowBgOver);
		if (!_background.isNull()) {
			p.drawImage(rect(), _background);
		}
		auto shade = QLinearGradient(0, 0, 0, height());
		shade.setColorAt(0, QColor(4, 17, 23, 80));
		shade.setColorAt(1, QColor(4, 17, 23, 240));
		p.fillRect(rect(), shade);
		const auto left = st::forgramStudioCardPadding * 2;
		const auto iconSize = st::forgramStudioBannerIcon;
		p.drawImage(QRect(left, st::forgramStudioBannerIconTop,
			iconSize, iconSize), _icon);
		p.setPen(QColor(u"#f0faf6"_q));
		p.setFont(st::forgramStudioTitleFont);
		p.drawText(left, st::forgramStudioBannerTitleTop
			+ st::forgramStudioTitleFont->ascent, u"Forgram Studio"_q);
		p.setFont(st::forgramStudioSubtitleFont);
		p.setPen(QColor(u"#b5d7cf"_q));
		const auto text = u"Твой мессенджер. Твой характер."_q;
		p.drawText(left, st::forgramStudioBannerSubtitleTop
			+ st::forgramStudioSubtitleFont->ascent,
			st::forgramStudioSubtitleFont->elided(text, width() - left * 2));
	}

private:
	QImage _background;
	QImage _icon;

};

class StudioCard final : public Ui::AbstractButton {
public:
	StudioCard(QWidget *parent, QString style, bool icon)
	: AbstractButton(parent)
	, _style(std::move(style))
	, _icon(icon)
	, _image(icon
		? Fork::Settings::IconFilePath(_style)
		: Fork::Settings::ThemeBackgroundPath(_style)) {
		setFocusPolicy(Qt::StrongFocus);
		style::PaletteChanged() | rpl::on_next([=] {
			update();
		}, lifetime());
	}

	QString accessibilityName() override {
		return _icon
			? Fork::Settings::IconDisplayName(_style)
			: Fork::Settings::ThemeDisplayName(_style);
	}

protected:
	int resizeGetHeight(int newWidth) override {
		return _icon
			? st::forgramStudioIconCardHeight
			: st::forgramStudioCardHeight;
	}

	void onStateChanged(State was, StateChangeSource source) override {
		update();
	}

	void paintEvent(QPaintEvent *e) override {
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto selected = (_icon
			? Fork::Settings::IconStyle()
			: Fork::Settings::ThemeStyle()) == _style;
		const auto border = st::forgramStudioBorder;
		const auto radius = st::forgramStudioRadius;
		const auto bounds = QRectF(rect()).adjusted(border, border, -border, -border);
		auto clip = QPainterPath();
		clip.addRoundedRect(bounds, radius, radius);
		p.setClipPath(clip);
		p.fillRect(rect(), isOver() ? st::windowBgRipple : st::windowBgOver);
		if (_icon) {
			const auto size = st::forgramStudioIconSize;
			p.drawImage(QRect((width() - size) / 2,
				st::forgramStudioIconTop, size, size), _image);
		} else {
			const auto preview = QRect(0, 0, width(), st::forgramStudioCardPreviewHeight);
			if (!_image.isNull()) {
				p.drawImage(preview, _image);
			} else {
				p.fillRect(preview, QColor(u"#17232b"_q));
			}
			auto shade = QLinearGradient(0, 0, 0, preview.height());
			shade.setColorAt(0, QColor(0, 0, 0, 0));
			shade.setColorAt(1, QColor(0, 0, 0, 130));
			p.fillRect(preview, shade);
			const auto gap = st::forgramStudioPreviewBubbleGap;
			const auto pad = st::forgramStudioCardPadding;
			const auto h = st::forgramStudioPreviewBubbleHeight;
			const auto r = st::forgramStudioPreviewBubbleRadius;
			const auto y = preview.height() - pad - h * 2 - gap;
			p.setPen(Qt::NoPen);
			p.setBrush(QColor(13, 27, 34, 235));
			p.drawRoundedRect(QRect(pad, y, width() * 2 / 3, h), r, r);
			p.setBrush(QColor(Fork::Settings::ThemeAccentColor(_style)));
			p.drawRoundedRect(QRect(width() / 3, y + h + gap,
				width() * 2 / 3 - pad, h), r, r);
		}
		p.setClipping(false);
		p.setPen(QPen(selected || hasFocus()
			? st::windowBgActive->c
			: st::windowSubTextFg->c,
			(selected || hasFocus()) ? border * 2 : border));
		if (!selected && !hasFocus()) {
			p.setOpacity(0.25);
		}
		p.setBrush(Qt::NoBrush);
		p.drawRoundedRect(bounds, radius, radius);
		p.setOpacity(1.0);
		p.setFont(st::forgramStudioCardLabelFont);
		p.setPen(selected ? st::windowActiveTextFg : st::windowFg);
		auto label = accessibilityName().section(u" ("_q, 0, 0);
		const auto pad = st::forgramStudioCardPadding;
		const auto labelY = _icon
			? st::forgramStudioIconLabelTop
			: st::forgramStudioCardLabelTop;
		const auto dot = st::forgramStudioSelectedSize;
		const auto reserve = selected ? dot + pad : 0;
		label = st::forgramStudioCardLabelFont->elided(
			label, width() - pad * 2 - reserve);
		p.drawText(pad, labelY + st::forgramStudioCardLabelFont->ascent, label);
		if (selected) {
			p.setPen(Qt::NoPen);
			p.setBrush(st::windowBgActive);
			p.drawEllipse(QRect(width() - pad - dot,
				labelY + (st::forgramStudioCardLabelFont->height - dot) / 2,
				dot, dot));
		}
	}

private:
	QString _style;
	bool _icon = false;
	QImage _image;

};

class StudioGrid final : public Ui::RpWidget {
public:
	StudioGrid(
		QWidget *parent,
		bool icons,
		Fn<void(QString)> chosen,
		rpl::producer<> refresh)
	: RpWidget(parent)
	, _icons(icons) {
		const auto styles = icons
			? Fork::Settings::AvailableIconStyles()
			: Fork::Settings::AvailableThemeStyles();
		for (const auto &style : styles) {
			const auto card = Ui::CreateChild<StudioCard>(this, style, icons);
			card->setClickedCallback([=] { chosen(style); });
			card->show();
			_cards.push_back(card);
		}
		std::move(refresh) | rpl::on_next([=] {
			for (const auto card : _cards) {
				card->update();
			}
		}, lifetime());
	}

protected:
	int resizeGetHeight(int newWidth) override {
		const auto gap = st::forgramStudioGap;
		const auto columns = _icons
			? std::clamp(newWidth / st::forgramStudioIconCardHeight, 1, 3)
			: std::clamp((newWidth + gap)
				/ (st::forgramStudioCardMinWidth + gap), 1, 3);
		const auto cellWidth = (newWidth - gap * (columns - 1)) / columns;
		const auto cellHeight = _icons
			? st::forgramStudioIconCardHeight
			: st::forgramStudioCardHeight;
		for (auto i = 0; i != int(_cards.size()); ++i) {
			_cards[i]->resizeToWidth(cellWidth);
			_cards[i]->move((i % columns) * (cellWidth + gap),
				(i / columns) * (cellHeight + gap));
		}
		const auto rows = (int(_cards.size()) + columns - 1) / columns;
		return rows * cellHeight + std::max(rows - 1, 0) * gap;
	}

private:
	bool _icons = false;
	std::vector<StudioCard*> _cards;

};


void BuildForgramControls(
		not_null<Ui::VerticalLayout*> content,
		not_null<Window::SessionController*> controller,
		bool isWelcomeModal) {
	const auto weakController = base::make_weak(controller);
	const auto refresh = std::make_shared<rpl::event_stream<>>();
	content->add(object_ptr<StudioBanner>(content), st::forgramStudioPadding);
	const auto search = content->add(object_ptr<Ui::InputField>(
		content, st::defaultInputField,
		rpl::single(u"Найти настройку Forgram"_q)), st::forgramStudioPadding);
	const auto tabs = content->add(object_ptr<Ui::SettingsSlider>(
		content, st::settingsSlider), st::forgramStudioPadding);
	tabs->setSections(std::vector<QString>{
		u"Оформление"_q, u"Удобство"_q, u"Приватность"_q, u"Плагины"_q });
	struct Group {
		Ui::SlideWrap<Ui::VerticalLayout> *wrap = nullptr;
		int category = 0;
		QString keywords;
	};
	const auto groups = std::make_shared<std::vector<Group>>();
	const auto addGroup = [&](int category, QString keywords) {
		const auto wrap = content->add(object_ptr<Ui::SlideWrap<Ui::VerticalLayout>>(
			content, object_ptr<Ui::VerticalLayout>(content)));
		groups->push_back({ wrap, category, std::move(keywords) });
		return wrap->entity();
	};
	const auto appearance = addGroup(0, u"оформление тема темы цвет лес сияние фон"_q);
	Ui::AddSubsectionTitle(appearance, rpl::single(u"Коллекция Forgram"_q));
	Ui::AddDividerText(appearance, rpl::single(
		u"Выберите настроение. Тема меняет цвета чатов, меню и сообщений."_q));
	appearance->add(object_ptr<StudioGrid>(appearance, false,
		[=](QString style) {
			if (const auto strong = weakController.get()) {
				strong->show(Box([=](not_null<Ui::GenericBox*> box) {
					box->setTitle(rpl::single(Fork::Settings::ThemeDisplayName(style)));
					box->setWidth(st::forgramStudioBoxWidth);
					box->addRow(object_ptr<StudioCard>(
						box->verticalLayout(), style, false), st::forgramStudioPadding);
					Ui::AddDividerText(box->verticalLayout(), rpl::single(
						u"Цвета применятся ко всему интерфейсу. Свои сообщения и настройки сохранятся."_q));
					box->addButton(rpl::single(u"Применить тему"_q), [=] {
						if (ApplyForgramTheme(style)) {
							Fork::Settings::SetCustomBackgroundPath(QString());
							refresh->fire({});
							box->closeBox();
						} else {
							box->setTitle(rpl::single(u"Не удалось загрузить файл темы"_q));
						}
					});
					box->addButton(rpl::single(u"Отмена"_q), [=] { box->closeBox(); });
				}));
			}
		}, refresh->events()), st::forgramStudioPadding);

	const auto icons = addGroup(0, u"оформление иконка иконки значок приложение"_q);
	Ui::AddSubsectionTitle(icons, rpl::single(u"Иконка приложения"_q));
	icons->add(object_ptr<StudioGrid>(icons, true, [=](QString style) {
		Fork::Settings::SetIconStyle(style);
		refresh->fire({});
	}, refresh->events()), st::forgramStudioPadding);

	const auto wallpaper = addGroup(0, u"обои свой фон изображение картинка сброс восстановить"_q);
	Ui::AddSubsectionTitle(wallpaper, rpl::single(u"Личные штрихи"_q));
	const auto bgLabel = [] {
		const auto path = Fork::Settings::CustomBackgroundPath();
		return path.isEmpty() ? u"Из выбранной темы"_q : QFileInfo(path).fileName();
	};
	auto bgText = rpl::single(bgLabel()) | rpl::then(
		refresh->events() | rpl::map(bgLabel));
	const auto pickBg = AddButtonWithLabel(wallpaper,
		rpl::single(u"Свой фон чата"_q), std::move(bgText),
		st::settingsButton, { &st::menuIconPhoto });
	pickBg->setClickedCallback([=] {
		const auto path = QFileDialog::getOpenFileName(pickBg,
			u"Выберите фон Forgram"_q, QString(),
			u"Изображения (*.png *.jpg *.jpeg *.webp)"_q);
		if (path.isEmpty()) {
			return;
		}
		Fork::Settings::SetCustomBackgroundPath(path);
		if (Fork::Settings::CustomBackgroundPath() == path) {
			ApplyCustomWallpaperNow(path);
			refresh->fire({});
		}
	});
	const auto themeBackground = AddButtonWithIcon(wallpaper,
		rpl::single(u"Вернуть фон выбранной темы"_q),
		st::settingsButton, { &st::menuIconPalette });
	themeBackground->setClickedCallback([=] {
		if (ApplyForgramTheme(Fork::Settings::ThemeStyle())) {
			Fork::Settings::SetCustomBackgroundPath(QString());
			refresh->fire({});
		}
	});

	const auto comfort = addGroup(1, u"удобство текст размер шрифт сообщения скругление папки быстрые действия"_q);
	Ui::AddSubsectionTitle(comfort, rpl::single(u"Интерфейс под себя"_q));
	const auto chatSettings = AddButtonWithIcon(comfort,
		rpl::single(u"Размер текста и оформление сообщений"_q),
		st::settingsButton, { &st::menuIconChatBubble });
	chatSettings->setClickedCallback([=] {
		if (const auto strong = weakController.get()) {
			strong->showSettings(ChatId());
		}
	});
	const auto folders = AddButtonWithIcon(comfort,
		rpl::single(u"Папки и порядок чатов"_q),
		st::settingsButton, { &st::menuIconManage });
	folders->setClickedCallback([=] {
		if (const auto strong = weakController.get()) {
			strong->showSettings(FoldersId());
		}
	});
	Ui::AddSkip(comfort);
	Ui::AddSubsectionTitle(comfort, rpl::single(u"Отправка и двойное нажатие"_q));
	SetupMessages(controller, comfort);

	const auto privacy = addGroup(2, u"приватность призрак ghost прочитано чтение печатает записывает сеть онлайн"_q);
	Ui::AddSubsectionTitle(privacy, rpl::single(u"Режим призрака"_q));
	Ui::AddDividerText(privacy, rpl::single(
		u"Выберите, какую активность Forgram будет отправлять в Telegram."_q));
	const auto addToggle = [&](QString title, const style::icon &icon,
			bool enabled, Fn<void(bool)> save) {
		const auto button = AddButtonWithIcon(privacy, rpl::single(std::move(title)),
			st::settingsButton, { &icon });
		button->toggleOn(rpl::single(enabled));
		button->toggledValue() | rpl::skip(1) | rpl::on_next(
			std::move(save), button->lifetime());
	};
	addToggle(u"Не отправлять «прочитано»"_q, st::menuIconMarkRead,
		Fork::Settings::GhostHideRead(), Fork::Settings::SetGhostHideRead);
	addToggle(u"Скрыть «печатает / записывает»"_q, st::menuIconChatBubble,
		Fork::Settings::GhostHideTyping(), Fork::Settings::SetGhostHideTyping);
	addToggle(u"Не отправлять статус «в сети»"_q, st::menuIconLock,
		Fork::Settings::GhostHideOnline(), Fork::Settings::SetGhostHideOnline);
	Ui::AddDividerText(privacy, rpl::single(
		u"Эти параметры относятся к этому клиенту. Другие подключённые устройства могут показывать вашу активность."_q));
	Ui::AddSkip(privacy);
	Ui::AddSubsectionTitle(privacy, rpl::single(u"Локальные инструменты"_q));
	Ui::AddDividerText(privacy, rpl::single(
		u"Галочки и копирование ID доступны по правому клику на чате. Локальная галочка видна только вам и не означает проверку Telegram."_q));

	const auto pluginsGroup = addGroup(3, u"плагины whisper расшифровка голос stt макросы расширения extera"_q);
	Ui::AddSubsectionTitle(pluginsGroup, rpl::single(u"Forgram Whisper — расшифровка голосовых"_q));
	const auto whisperStatusLabel = [] {
		return Fork::Whisper::StatusText();
	};
	auto whisperStatusText = rpl::single(whisperStatusLabel()) | rpl::then(
		refresh->events() | rpl::map(whisperStatusLabel));
	const auto installWhisper = AddButtonWithLabel(
		pluginsGroup,
		rpl::single(u"Установить Whisper + модель Base (~145 МБ)"_q),
		std::move(whisperStatusText),
		st::settingsButton,
		{ &st::menuIconChatBubble });
	installWhisper->setClickedCallback([=] {
		if (const auto strong = weakController.get()) {
			strong->showToast(u"Начинаем скачивание Whisper + модели Base..."_q);
		}
		Fork::Whisper::InstallAsync(
			[=](QString progress) {
				if (const auto strong = weakController.get()) {
					strong->showToast(progress);
				}
			},
			[=](bool ok, QString message) {
				if (const auto strong = weakController.get()) {
					strong->showToast(message);
				}
				refresh->fire({});
			});
	});
	const auto openWhisperDir = AddButtonWithIcon(
		pluginsGroup,
		rpl::single(u"Открыть папку Whisper"_q),
		st::settingsButton,
		{ &st::menuIconManage });
	openWhisperDir->setClickedCallback([=] {
		const auto dir = Fork::Whisper::WhisperDirPath();
		QDir().mkpath(dir);
		QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
	});
	Ui::AddDividerText(pluginsGroup, rpl::single(
		u"Локальная расшифровка голосовых и кружочков без Telegram Premium. Работает на вашем ПК без отправки аудио на сторонние серверы."_q));

	Ui::AddSkip(pluginsGroup);
	Ui::AddSubsectionTitle(pluginsGroup, rpl::single(u"Плагины Forgram (.fgplugin.json / .plugin)"_q));
	for (const auto &plugin : Fork::Plugins::ListPlugins()) {
		const auto pluginId = plugin.id;
		const auto label = plugin.name + u" v"_q + plugin.version;
		const auto btn = AddButtonWithIcon(
			pluginsGroup,
			rpl::single(label),
			st::settingsButton,
			{ &st::menuIconManage });
		btn->toggleOn(rpl::single(plugin.enabled));
		btn->toggledValue() | rpl::skip(1) | rpl::on_next([=](bool on) {
			Fork::Plugins::SetPluginEnabled(pluginId, on);
		}, btn->lifetime());
	}
	const auto installPluginBtn = AddButtonWithIcon(
		pluginsGroup,
		rpl::single(u"Установить плагин из файла..."_q),
		st::settingsButton,
		{ &st::menuIconAddToFolder });
	installPluginBtn->setClickedCallback([=] {
		const auto path = QFileDialog::getOpenFileName(
			installPluginBtn,
			u"Выберите плагин Forgram"_q,
			QString(),
			u"Плагины (*.fgplugin.json *.json *.plugin *.py)"_q);
		if (path.isEmpty()) {
			return;
		}
		QString err;
		if (Fork::Plugins::InstallPluginFile(path, &err)) {
			if (const auto strong = weakController.get()) {
				strong->showToast(u"Плагин установлен! Переоткройте Forgram Studio для обновления списка."_q);
			}
			refresh->fire({});
		} else if (const auto strong = weakController.get()) {
			strong->showToast(err.isEmpty() ? u"Не удалось установить плагин."_q : err);
		}
	});
	const auto openPluginsDir = AddButtonWithIcon(
		pluginsGroup,
		rpl::single(u"Открыть папку плагинов"_q),
		st::settingsButton,
		{ &st::menuIconManage });
	openPluginsDir->setClickedCallback([=] {
		const auto dir = Fork::Plugins::PluginsDirPath();
		QDir().mkpath(dir);
		QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
	});
	Ui::AddDividerText(pluginsGroup, rpl::single(
		u"В комплекте уже идёт плагин Forgram Macros (.shrug, .lenny, .forgram). Поддерживаются пользовательские .fgplugin.json и дескрипторы .plugin."_q));

	const auto empty = content->add(object_ptr<Ui::SlideWrap<Ui::FlatLabel>>(
		content, object_ptr<Ui::FlatLabel>(content,
			rpl::single(u"Ничего не найдено. Попробуйте другое название."_q),
			st::defaultFlatLabel)), st::forgramStudioPadding);
	const auto filter = [=] {
		const auto query = search->getLastText().trimmed();
		auto found = false;
		for (const auto &group : *groups) {
			const auto show = query.isEmpty()
				? (tabs->activeSection() == group.category)
				: group.keywords.contains(query, Qt::CaseInsensitive);
			group.wrap->toggle(show, anim::type::instant);
			found = found || show;
		}
		empty->toggle(!found, anim::type::instant);
	};
	search->changes() | rpl::on_next(filter, search->lifetime());
	tabs->sectionActivated() | rpl::on_next([=](int section) {
		search->setText(QString());
		filter();
	}, tabs->lifetime());
	filter();
}


class Forgram : public Section<Forgram> {
public:
	Forgram(
		QWidget *parent,
		not_null<Window::SessionController*> controller);

	[[nodiscard]] rpl::producer<QString> title() override;

private:
	void setupContent();

};

Forgram::Forgram(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	setupContent();
}

rpl::producer<QString> Forgram::title() {
	return rpl::single(u"Forgram Studio"_q);
}

void Forgram::setupContent() {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);

	Ui::AddSkip(content);
	BuildForgramControls(content, controller(), false);
	Ui::AddSkip(content);


	Ui::ResizeFitChild(this, content);
}

} // namespace

bool ApplyForgramTheme(const QString &style) {
	const auto themePath = Fork::Settings::ThemeFilePath(style);
	if (themePath.isEmpty() || !Window::Theme::Apply(themePath)) {
		return false;
	}
	Window::Theme::SetNightModeValue(true);
	Window::Theme::KeepApplied();
	Fork::Settings::SetThemeStyle(style);
	return true;
}

void ShowForgramWelcomeBox(not_null<Window::SessionController*> controller) {
	controller->show(Box([=](not_null<Ui::GenericBox*> box) {
		box->setTitle(rpl::single(u"Добро пожаловать в Forgram"_q));
		box->setWidth(st::forgramStudioBoxWidth);
		box->setMaxHeight(st::forgramStudioWelcomeMaxHeight);
		const auto content = box->verticalLayout();
		Ui::AddSubsectionTitle(
			content,
			rpl::single(u"Настройте приватность и стиль сразу под себя:"_q));
		BuildForgramControls(content, controller, true);
		Ui::AddSkip(content);
		box->addButton(rpl::single(u"Готово — начать работу"_q), [=] {
			Fork::Settings::SetSetupCompleted(true);
			box->closeBox();
		});
	}));
}

Type ForgramId() {
	return Forgram::Id();
}

} // namespace Settings
