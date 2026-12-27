/*
This file is part of Forgram (custom Telegram Desktop fork),
for license and copyright information please follow:
https://github.com/telegramdesktop/tdesktop/blob/master/LEGAL
*/
#pragma once

#include <QtCore/QString>
#include <functional>

namespace Fork::Whisper {

[[nodiscard]] QString WhisperDirPath();
[[nodiscard]] QString BinaryPath();
[[nodiscard]] QString ModelPath();
[[nodiscard]] bool IsReady();
[[nodiscard]] QString StatusText();

void InstallAsync(
	std::function<void(QString)> onProgress,
	std::function<void(bool, QString)> onDone);

void TranscribeMediaAsync(
	const QString &mediaPath,
	std::function<void(bool, QString)> onDone);

} // namespace Fork::Whisper
