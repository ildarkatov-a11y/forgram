/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include "settings/settings_type.h"

namespace Window {
class SessionController;
} // namespace Window

namespace Settings {

[[nodiscard]] Type ForgramId();
bool ApplyForgramTheme(const QString &style);
void ShowForgramWelcomeBox(not_null<Window::SessionController*> controller);

} // namespace Settings
