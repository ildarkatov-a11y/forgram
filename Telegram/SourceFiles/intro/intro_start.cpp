/*
This file is part of Telegram Desktop,
the official desktop application for the Telegram messaging service.

For license and copyright information please follow this link:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#include "intro/intro_start.h"

#include "intro/intro_qr.h"
#include "fork/fork_settings.h"
#include "settings/sections/settings_forgram.h"
#include "lang/lang_keys.h"
#include "main/main_account.h"
#include "main/main_app_config.h"

namespace Intro {
namespace details {

StartWidget::StartWidget(
	QWidget *parent,
	not_null<Main::Account*> account,
	not_null<Data*> data)
: Step(parent, account, data, true) {
	if (!Fork::Settings::SetupCompleted()) {
		Settings::ApplyForgramTheme(Fork::Settings::ThemeStyle());
	}
	setMouseTracking(true);
	setTitleText(rpl::single(u"Forgram"_q));
	setDescriptionText(rpl::single(
		u"Твой Telegram. Твой характер.\nТемы, приватность и свобода настройки."_q));
	show();
}

void StartWidget::submit() {
	account().destroyStaleAuthorizationKeys();
	goNext<QrWidget>();
}

rpl::producer<QString> StartWidget::nextButtonText() const {
	return rpl::single(u"Войти в Forgram"_q);
}

rpl::producer<> StartWidget::nextButtonFocusRequests() const {
	return _nextButtonFocusRequests.events();
}

void StartWidget::activate() {
	Step::activate();
	setInnerFocus();
}

void StartWidget::setInnerFocus() {
	_nextButtonFocusRequests.fire({});
}

} // namespace details
} // namespace Intro
